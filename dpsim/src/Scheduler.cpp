/* Copyright 2017-2021 Institute for Automation of Complex Power Systems,
 *                     EONERC, RWTH Aachen University
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 *********************************************************************************/

#include <dpsim/Scheduler.h>

#include <algorithm>

#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

using namespace CPS;
using namespace DPsim;

CPS::AttributeBase::Ptr Scheduler::external;

void Scheduler::initMeasurements(const Task::List &tasks) {
  // Fill map here already since it's not protected by a mutex
  for (auto task : tasks) {
    mMeasurements[task.get()] = TaskMeasurement{};
  }
}

void Scheduler::updateMeasurement(Task *ptr, TaskTime time) {
  auto &measurement = mMeasurements[ptr];
  if (measurement.count == 0) {
    measurement.minimum = time;
    measurement.maximum = time;
  } else {
    measurement.minimum = std::min(measurement.minimum, time);
    measurement.maximum = std::max(measurement.maximum, time);
  }
  measurement.total += time;
  ++measurement.count;
}

void Scheduler::writeMeasurements(String filename) {
  const auto parentPath = std::filesystem::path(filename).parent_path();
  if (!parentPath.empty())
    std::filesystem::create_directories(parentPath);
  std::ofstream os(filename);
  os << "task,avg_ns,min_ns,max_ns,total_ns,calls\n";
  for (auto &pair : mMeasurements) {
    const auto &measurement = pair.second;
    const TaskTime average = getAveragedMeasurement(pair.first);
    // Keep the average in column two for readMeasurements(); also record its
    // range and sample count without retaining every per-step sample.
    os << pair.first->toString() << "," << average.count() << ","
       << measurement.minimum.count() << "," << measurement.maximum.count()
       << "," << measurement.total.count() << "," << measurement.count
       << std::endl;
  }
  os.close();
}

void Scheduler::readMeasurements(
    String filename, std::unordered_map<String, TaskTime::rep> &measurements) {
  std::ifstream fs(filename);
  if (!fs.good())
    throw SchedulingException();

  String name;
  while (fs.good()) {
    std::string line;
    std::getline(fs, line);
    if (line.rfind("task,", 0) == 0)
      continue;
    int idx = static_cast<UInt>(line.find(','));
    if (idx == -1) {
      if (line.empty())
        continue;
      throw SchedulingException();
    }
    measurements[line.substr(0, idx)] = std::stol(line.substr(idx + 1));
  }
}

Scheduler::TaskTime Scheduler::getAveragedMeasurement(CPS::Task *task) {
  const auto &measurement = mMeasurements[task];
  if (measurement.count == 0)
    return TaskTime::zero();
  return measurement.total / measurement.count;
}

void Scheduler::resolveDeps(Task::List &tasks, Edges &inEdges,
                            Edges &outEdges) {
  // A task can be exposed through more than one component/interface path.
  // The scheduler graph is keyed by task identity, so retaining duplicate
  // pointers makes Kahn's algorithm count one graph node multiple times and
  // can falsely report a cycle. Keep the first registration of each task.
  std::unordered_set<Task::Ptr> uniqueTasks;
  Task::List deduplicatedTasks;
  deduplicatedTasks.reserve(tasks.size() + 1);
  for (const auto &task : tasks) {
    if (uniqueTasks.insert(task).second)
      deduplicatedTasks.push_back(task);
  }
  tasks.swap(deduplicatedTasks);

  // Create graph (list of out/in edges for each node) from attribute dependencies
  tasks.push_back(mRoot);
  std::unordered_map<AttributeBase::Ptr, std::deque<Task::Ptr>,
                     std::hash<AttributeBase::Ptr>,
                     CPS::AttributeEq<AttributeBase>>
      dependencies;
  std::unordered_set<AttributeBase::Ptr, std::hash<AttributeBase::Ptr>,
                     CPS::AttributeEq<AttributeBase>>
      prevStepDependencies;
  for (auto task : tasks) {
    for (AttributeBase::Ptr attr : task->getAttributeDependencies()) {
      /// CHECK: Having external be the nullptr can lead to segfaults rather quickly. Maybe make it a special kind of attribute
      if (attr.getPtr() != Scheduler::external.getPtr()) {
        AttributeBase::Set attrDependencies = attr->getDependencies();
        for (AttributeBase::Ptr dep : attrDependencies) {
          dependencies[dep].push_back(task);
        }
      } else {
        dependencies[attr].push_back(task);
      }
    }
    for (AttributeBase::Ptr attr : task->getPrevStepDependencies()) {
      prevStepDependencies.insert(attr);
    }
  }

  for (auto from : tasks) {
    for (AttributeBase::Ptr attr : from->getModifiedAttributes()) {
      for (auto to : dependencies[attr]) {
        outEdges[from].push_back(to);
        inEdges[to].push_back(from);
      }
      if (prevStepDependencies.count(attr)) {
        outEdges[from].push_back(mRoot);
        inEdges[mRoot].push_back(from);
      }
    }
  }
}

void Scheduler::topologicalSort(const Task::List &tasks, const Edges &inEdges,
                                const Edges &outEdges,
                                Task::List &sortedTasks) {
  sortedTasks.clear();

  // do a breadth-first search backwards from the root node first to filter
  // out unnecessary nodes
  std::deque<Task::Ptr> q;
  std::unordered_set<Task::Ptr> visited;

  q.push_back(mRoot);
  while (!q.empty()) {
    auto t = q.front();
    q.pop_front();
    if (visited.count(t))
      continue;

    visited.insert(t);
    const auto dependencies = inEdges.find(t);
    if (dependencies == inEdges.end())
      continue;
    for (auto dep : dependencies->second) {
      if (!visited.count(dep)) {
        q.push_back(dep);
      }
    }
  }

  // Kahn's algorithm with per-node incoming-edge counts avoids repeatedly
  // erasing predecessor lists. The old implementation scanned an entire
  // deque for every edge, which became quadratic on large DP models.
  std::unordered_map<Task::Ptr, size_t> remainingDependencies;
  remainingDependencies.reserve(tasks.size());
  for (auto t : tasks) {
    const auto dependencies = inEdges.find(t);
    const size_t count =
        dependencies == inEdges.end() ? 0 : dependencies->second.size();
    remainingDependencies.emplace(t, count);
    if (count == 0) {
      q.push_back(t);
    }
  }
  size_t processed = 0;
  size_t dropped = 0;
  while (!q.empty()) {
    Task::Ptr t = q.front();
    q.pop_front();
    if (!visited.count(t)) {
      // Don't schedule unneeded tasks, but process them for cycle detection.
      ++dropped;
    } else if (t != mRoot) {
      sortedTasks.push_back(t);
    }
    ++processed;

    const auto dependents = outEdges.find(t);
    if (dependents == outEdges.end())
      continue;
    for (auto after : dependents->second) {
      auto remaining = remainingDependencies.find(after);
      if (remaining == remainingDependencies.end() || remaining->second == 0)
        continue;
      if (--remaining->second == 0) {
        q.push_back(after);
      }
    }
  }

  if (processed != tasks.size())
    throw SchedulingException();
  if (dropped > 0 && mSLog->should_log(spdlog::level::info))
    SPDLOG_LOGGER_INFO(mSLog, "Dropped {} unneeded task(s)", dropped);
}

void Scheduler::levelSchedule(const Task::List &tasks, const Edges &inEdges,
                              const Edges &outEdges,
                              std::vector<Task::List> &levels) {
  std::unordered_map<Task::Ptr, int> time;

  for (auto task : tasks) {
    if (inEdges.find(task) == inEdges.end() || inEdges.at(task).empty()) {
      time[task] = 0;
    } else {
      int maxdist = 0;
      for (auto before : inEdges.at(task)) {
        if (time[before] > maxdist)
          maxdist = time[before];
      }
      time[task] = maxdist + 1;
    }
  }

  levels.clear();
  levels.resize(time[tasks.back()] + 1);
  for (auto task : tasks) {
    levels[time[task]].push_back(task);
  }
}

void BarrierTask::addBarrier(Barrier *b) { mBarriers.push_back(b); }

void BarrierTask::execute(Real time, Int timeStepCount) {
  if (mBarriers.size() == 1) {
    mBarriers[0]->wait();
  } else {
    for (size_t i = 0; i < mBarriers.size() - 1; i++) {
      mBarriers[i]->signal();
    }
    mBarriers[mBarriers.size() - 1]->wait();
  }
}
