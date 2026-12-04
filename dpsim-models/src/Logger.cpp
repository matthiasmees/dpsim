/* Copyright 2017-2021 Institute for Automation of Complex Power Systems,
 *                     EONERC, RWTH Aachen University
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 *********************************************************************************/

#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>

#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <dpsim-models/Filesystem.h>
#include <dpsim-models/Logger.h>

using namespace CPS;

namespace {
class FilesystemFileSink final : public spdlog::sinks::base_sink<std::mutex> {
public:
  FilesystemFileSink(const fs::path &path, bool truncate)
      : mFile(path, std::ios_base::out |
                         (truncate ? std::ios_base::trunc : std::ios_base::app)) {
    if (!mFile.is_open())
      throw spdlog::spdlog_ex("Failed to open DPsim log file.");
  }

protected:
  void sink_it_(const spdlog::details::log_msg &message) override {
    spdlog::memory_buf_t formatted;
    this->formatter_->format(message, formatted);
    mFile.write(formatted.data(),
                static_cast<std::streamsize>(formatted.size()));
    if (!mFile)
      throw spdlog::spdlog_ex("Failed to write DPsim log file.");
  }

  void flush_() override {
    mFile.flush();
    if (!mFile)
      throw spdlog::spdlog_ex("Failed to flush DPsim log file.");
  }

private:
  std::ofstream mFile;
};
} // namespace

void Logger::setLogLevel(std::shared_ptr<spdlog::logger> logger,
                         Logger::Level level) {
  logger->set_level(level);
}

void Logger::setLogPattern(std::shared_ptr<spdlog::logger> logger,
                           std::string pattern) {
  logger->set_pattern(pattern);
}

// #### to string methods ####
String Logger::matrixToString(const Matrix &mat) {
  std::stringstream ss;
  ss << std::scientific << "\n" << mat;
  return ss.str();
}

String Logger::matrixCompToString(const MatrixComp &mat) {
  std::stringstream ss;
  ss << std::scientific << "\n" << mat;
  return ss.str();
}

String Logger::sparseMatrixToString(const SparseMatrix &mat) {
  return matrixToString(Matrix(mat));
}

String Logger::sparseMatrixCompToString(const SparseMatrixComp &mat) {
  return matrixCompToString(MatrixComp(mat));
}

String Logger::phasorMatrixToString(const MatrixComp &mat) {
  std::stringstream ss;
  ss << std::scientific << Math::abs(mat) << "\n\n" << Math::phase(mat);
  return ss.str();
}

String Logger::phasorToString(const Complex &num) {
  std::stringstream ss;
  ss << std::defaultfloat << Math::abs(num) << "<" << Math::phaseDeg(num);
  return ss.str();
}

String Logger::complexToString(const Complex &num) {
  std::stringstream ss;
  ss << std::defaultfloat << num.real() << "+j" << num.imag();
  return ss.str();
}

String Logger::realToString(const Real &num) {
  std::stringstream ss;
  ss << std::defaultfloat << num;
  return ss.str();
}

String Logger::prefix() {
  char *p = getenv("CPS_LOG_PREFIX");

  return p ? p : "";
}

String Logger::logDir() {
  char *p = getenv("CPS_LOG_DIR");

  return p ? p : "logs";
}

fs::path Logger::logDirPath() {
#ifdef _WIN32
  if (const wchar_t *path = _wgetenv(L"CPS_LOG_DIR"))
    return fs::path(path);
#else
  if (const char *path = getenv("CPS_LOG_DIR"))
    return fs::path(path);
#endif
  return fs::path("logs");
}

/// Set env variable CPS_LOG_DIR and overwrite
void Logger::setLogDir(String path) {
#ifdef _WIN32
  _putenv_s("CPS_LOG_DIR", path.c_str());
#else
  setenv("CPS_LOG_DIR", path.c_str(), 1);
#endif
}

void Logger::setLogDirPath(fs::path path) {
#ifdef _WIN32
  _wputenv_s(L"CPS_LOG_DIR", path.c_str());
#else
  setenv("CPS_LOG_DIR", path.c_str(), 1);
#endif
}

String Logger::getCSVColumnNames(std::vector<String> names) {
  std::stringstream ss;
  ss << std::right << std::setw(14) << "time";
  for (auto name : names) {
    ss << ", " << std::right << std::setw(13) << name;
  }
  ss << '\n';

  return ss.str();
}

String Logger::getCSVLineFromData(Real time, Real data) {
  std::stringstream ss;
  ss << std::scientific << std::right << std::setw(14) << time;
  ss << ", " << std::right << std::setw(13) << data;
  ss << '\n';

  return ss.str();
}

String Logger::getCSVLineFromData(Real time, const Matrix &data) {
  std::stringstream ss;
  ss << std::scientific << std::right << std::setw(14) << time;
  for (Int i = 0; i < data.rows(); i++) {
    ss << ", " << std::right << std::setw(13) << data(i, 0);
  }
  ss << '\n';

  return ss.str();
}

String Logger::getCSVLineFromData(Real time, const MatrixComp &data) {
  std::stringstream ss;
  ss << std::scientific << std::right << std::setw(14) << time;
  for (Int i = 0; i < data.rows(); i++) {
    ss << ", " << std::right << std::setw(13) << data(i, 0);
  }
  ss << '\n';

  return ss.str();
}

Logger::Log Logger::get(const std::string &name, Level filelevel,
                        Level clilevel) {
  Logger::Log logger = spdlog::get(name);

  if (!logger) {
    logger = create(name, filelevel, clilevel);
  }

  return logger;
}

Logger::Log Logger::create(const std::string &name, Level filelevel,
                           Level clilevel) {
  const fs::path filename = Logger::logDirPath() / (name + ".log");
  std::vector<spdlog::sink_ptr> sinks;
  Logger::Log ret;

  // Create log folder if it does not exist
  if (filename.has_parent_path() && !fs::exists(filename.parent_path()))
    fs::create_directories(filename.parent_path());

  if (clilevel != Logger::Level::off) {
    auto console_sink = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    console_sink->set_level(clilevel);
    console_sink->set_pattern(
        fmt::format("{}[%T.%f %n %^%l%$] %v", CPS::Logger::prefix()));
    sinks.push_back(console_sink);
  }

  if (filelevel != Logger::Level::off) {
    auto file_sink = std::make_shared<FilesystemFileSink>(filename, true);
    file_sink->set_level(filelevel);
    file_sink->set_pattern(prefix() + "[%L] %v");
    sinks.push_back(file_sink);
  }

  if (filelevel == Logger::Level::off && clilevel == Logger::Level::off) {
    ret = spdlog::create<spdlog::sinks::null_sink_st>(name);
  } else {
    ret = std::make_shared<spdlog::logger>(name, begin(sinks), end(sinks));
  }

  return ret;
}
