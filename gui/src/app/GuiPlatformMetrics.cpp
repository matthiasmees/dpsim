// SPDX-License-Identifier: MPL-2.0

#include "GuiPlatformMetrics.h"

#include <QByteArray>
#include <QFile>
#include <QList>

#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
#include <sys/resource.h>
#endif

#if defined(Q_OS_MACOS)
#include <mach/mach.h>
#include <mach/task_info.h>
#elif defined(Q_OS_WIN)
#define NOMINMAX
#define PSAPI_VERSION 2
#include <psapi.h>
#include <windows.h>
#endif

namespace GuiPlatformMetrics {
namespace {

#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
qint64 timevalToMilliseconds(const timeval &value) {
  return static_cast<qint64>(value.tv_sec) * 1000 + value.tv_usec / 1000;
}
#endif

} // namespace

ProcessSnapshot currentProcess() {
  ProcessSnapshot snapshot;
#if defined(Q_OS_LINUX)
  QFile statusFile(QStringLiteral("/proc/self/status"));
  if (statusFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
    const QList<QByteArray> statusLines = statusFile.readAll().split('\n');
    for (const QByteArray &line : statusLines) {
      const qsizetype separator = line.indexOf(':');
      if (separator < 0)
        continue;
      bool valid = false;
      const QByteArray value =
          line.mid(separator + 1).trimmed().split(' ').first();
      if (line.startsWith("VmRSS:")) {
        const qint64 amount = value.toLongLong(&valid);
        if (valid)
          snapshot.residentMemoryKiB = amount;
      } else if (line.startsWith("VmHWM:")) {
        const qint64 amount = value.toLongLong(&valid);
        if (valid)
          snapshot.peakResidentMemoryKiB = amount;
      }
    }
  }
  struct rusage usage {};
  if (getrusage(RUSAGE_SELF, &usage) == 0) {
    snapshot.userCpuMs = timevalToMilliseconds(usage.ru_utime);
    snapshot.systemCpuMs = timevalToMilliseconds(usage.ru_stime);
    if (snapshot.peakResidentMemoryKiB < 0)
      snapshot.peakResidentMemoryKiB = usage.ru_maxrss;
  }
#elif defined(Q_OS_MACOS)
  mach_task_basic_info_data_t taskInfo{};
  mach_msg_type_number_t taskInfoCount = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO,
                reinterpret_cast<task_info_t>(&taskInfo),
                &taskInfoCount) == KERN_SUCCESS) {
    snapshot.residentMemoryKiB =
        static_cast<qint64>(taskInfo.resident_size / 1024);
    snapshot.peakResidentMemoryKiB =
        static_cast<qint64>(taskInfo.resident_size_max / 1024);
  }
  struct rusage usage {};
  if (getrusage(RUSAGE_SELF, &usage) == 0) {
    snapshot.userCpuMs = timevalToMilliseconds(usage.ru_utime);
    snapshot.systemCpuMs = timevalToMilliseconds(usage.ru_stime);
    if (snapshot.peakResidentMemoryKiB < 0)
      snapshot.peakResidentMemoryKiB = usage.ru_maxrss / 1024;
  }
#elif defined(Q_OS_WIN)
  PROCESS_MEMORY_COUNTERS_EX memory{};
  memory.cb = sizeof(memory);
  if (GetProcessMemoryInfo(GetCurrentProcess(),
                           reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memory),
                           sizeof(memory))) {
    snapshot.residentMemoryKiB =
        static_cast<qint64>(memory.WorkingSetSize / 1024);
    snapshot.peakResidentMemoryKiB =
        static_cast<qint64>(memory.PeakWorkingSetSize / 1024);
  }

  FILETIME creationTime{}, exitTime{}, kernelTime{}, userTime{};
  if (GetProcessTimes(GetCurrentProcess(), &creationTime, &exitTime,
                      &kernelTime, &userTime)) {
    ULARGE_INTEGER userTicks{};
    userTicks.LowPart = userTime.dwLowDateTime;
    userTicks.HighPart = userTime.dwHighDateTime;
    ULARGE_INTEGER kernelTicks{};
    kernelTicks.LowPart = kernelTime.dwLowDateTime;
    kernelTicks.HighPart = kernelTime.dwHighDateTime;
    snapshot.userCpuMs = static_cast<qint64>(userTicks.QuadPart / 10000ULL);
    snapshot.systemCpuMs = static_cast<qint64>(kernelTicks.QuadPart / 10000ULL);
  }
#endif
  return snapshot;
}

} // namespace GuiPlatformMetrics
