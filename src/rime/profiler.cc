//
// Copyright RIME Developers
// Distributed under the BSD License
//
#include <rime/profiler.h>

#ifdef RIME_ENABLE_PROFILING

#include <cinttypes>
#include <cstdio>
#include <cstdlib>

namespace rime {

namespace {

FILE* GetProfileOutput() {
  static FILE* file = nullptr;
  static bool initialized = false;
  if (!initialized) {
    initialized = true;
    const char* path = std::getenv("RIME_PROFILE_LOG");
    if (path && path[0]) {
      file = std::fopen(path, "a");
      if (!file) {
        std::fprintf(stderr,
                     "[PROFILE] failed to open '%s', falling back to stderr\n",
                     path);
      }
    }
  }
  return file ? file : stderr;
}

}  // namespace

ProfileManager::ProfileManager() = default;

ProfileManager& ProfileManager::instance() {
  static ProfileManager manager;
  return manager;
}

void ProfileManager::set_callback(ComponentCallback callback) {
  callback_ = std::move(callback);
}

void ProfileManager::OnComponentTiming(const std::string& type,
                                       const std::string& name,
                                       int64_t elapsed_ns) {
  if (callback_) {
    callback_(type, name, elapsed_ns);
    return;
  }
  std::fprintf(GetProfileOutput(),
               "[PROFILE] %-15s %-30s %8" PRId64 " ns (%7.3f µs)\n",
               type.c_str(), name.c_str(), elapsed_ns, elapsed_ns / 1000.0);
}

ScopedComponentProfiler::ScopedComponentProfiler(const std::string& type,
                                                 const std::string& name)
    : type_(type), name_(name), start_(std::chrono::steady_clock::now()) {}

ScopedComponentProfiler::~ScopedComponentProfiler() {
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now() - start_)
                           .count();
  ProfileManager::instance().OnComponentTiming(type_, name_, elapsed);
}

}  // namespace rime

#endif  // RIME_ENABLE_PROFILING
