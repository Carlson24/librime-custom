//
// Copyright RIME Developers
// Distributed under the BSD License
//
#ifndef RIME_PROFILER_H_
#define RIME_PROFILER_H_

#include <rime/build_config.h>

#ifdef RIME_ENABLE_PROFILING

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>

namespace rime {

class ProfileManager {
 public:
  using ComponentCallback = std::function<void(const std::string& type,
                                               const std::string& name,
                                               int64_t elapsed_ns)>;

  void OnComponentTiming(const std::string& type,
                         const std::string& name,
                         int64_t elapsed_ns);

  void set_callback(ComponentCallback callback);

  static ProfileManager& instance();

 private:
  ProfileManager();
  ComponentCallback callback_;
};

class ScopedComponentProfiler {
 public:
  ScopedComponentProfiler(const std::string& type, const std::string& name);
  ~ScopedComponentProfiler();

  ScopedComponentProfiler(const ScopedComponentProfiler&) = delete;
  ScopedComponentProfiler& operator=(const ScopedComponentProfiler&) = delete;

 private:
  std::string type_;
  std::string name_;
  std::chrono::steady_clock::time_point start_;
};

}  // namespace rime

#define RIME_PROFILE_DETAIL_CONCAT_(a, b) a##b
#define RIME_PROFILE_DETAIL_CONCAT(a, b) RIME_PROFILE_DETAIL_CONCAT_(a, b)

// The arguments are not evaluated when profiling is disabled, so callers may
// pass expressions that are only needed for the profile entry.
#define RIME_PROFILE_SCOPE(type, name)                      \
  rime::ScopedComponentProfiler RIME_PROFILE_DETAIL_CONCAT( \
      _rime_profile_, __LINE__)(type, name)

#else  // RIME_ENABLE_PROFILING

#define RIME_PROFILE_SCOPE(type, name) ((void)0)

#endif  // RIME_ENABLE_PROFILING

#endif  // RIME_PROFILER_H_
