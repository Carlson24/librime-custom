//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2011-12-01 GONG Chen <chen.sst@gmail.com>
//
#include <chrono>
#include <exception>
#include <utility>

#include <rime/common.h>
#include <rime/deployer.h>

namespace rime {

Deployer::Deployer()
    : shared_data_dir("."),
      user_data_dir("."),
      prebuilt_data_dir("build"),
      staging_dir("build"),
      sync_dir("sync"),
      user_id("unknown"),
      backup_config_files(true) {}

Deployer::~Deployer() {
  JoinWorkThread();
}

bool Deployer::RunTask(const string& task_name, TaskInitializer arg) {
  auto* c = DeploymentTask::Require(task_name);
  if (!c) {
    LOG(ERROR) << "unknown deployment task: " << task_name;
    return false;
  }
  the<DeploymentTask> t(c->Create(arg));
  if (!t) {
    LOG(ERROR) << "error creating deployment task: " << task_name;
    return false;
  }
  return t->Run(this);
}

bool Deployer::ScheduleTask(const string& task_name, TaskInitializer arg) {
  auto* c = DeploymentTask::Require(task_name);
  if (!c) {
    LOG(ERROR) << "unknown deployment task: " << task_name;
    return false;
  }
  an<DeploymentTask> t(c->Create(arg));
  if (!t) {
    LOG(ERROR) << "error creating deployment task: " << task_name;
    return false;
  }
  ScheduleTask(t);
  return true;
}

void Deployer::ScheduleTask(an<DeploymentTask> task) {
  std::lock_guard<std::mutex> lock(mutex_);
  pending_tasks_.push(task);
}

an<DeploymentTask> Deployer::NextTask() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!pending_tasks_.empty()) {
    auto result = pending_tasks_.front();
    pending_tasks_.pop();
    return result;
  }
  // there is still chance that a task is added by another thread
  // right after this call... careful.
  return nullptr;
}

bool Deployer::HasPendingTasks() {
  std::lock_guard<std::mutex> lock(mutex_);
  return !pending_tasks_.empty();
}

bool Deployer::AddDeployTaskProvider(DeployTaskProvider provider) {
  if (!provider)
    return false;
  std::lock_guard<std::mutex> lock(mutex_);
  deploy_task_providers_.push_back(std::move(provider));
  return true;
}

void Deployer::ClearDeployTaskProviders() {
  std::lock_guard<std::mutex> lock(mutex_);
  deploy_task_providers_.clear();
}

bool Deployer::AddSchemaUpdateProvider(SchemaUpdateProvider provider) {
  if (!provider)
    return false;
  std::lock_guard<std::mutex> lock(mutex_);
  schema_update_providers_.push_back(std::move(provider));
  return true;
}

void Deployer::ClearSchemaUpdateProviders() {
  std::lock_guard<std::mutex> lock(mutex_);
  schema_update_providers_.clear();
}

int Deployer::InvokeDeployTaskProviders() {
  vector<DeployTaskProvider> providers;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    providers = deploy_task_providers_;
  }
  int failure = 0;
  for (auto& provider : providers) {
    try {
      if (!provider(this)) {
        ++failure;
        LOG(ERROR) << "Deploy task provider failed.";
      }
    } catch (const std::exception& ex) {
      ++failure;
      LOG(ERROR) << "Error in deploy task provider: " << ex.what();
    } catch (...) {
      ++failure;
      LOG(ERROR) << "Unknown error in deploy task provider.";
    }
  }
  return failure;
}

int Deployer::InvokeSchemaUpdateProviders(const string& schema_id) {
  vector<SchemaUpdateProvider> providers;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    providers = schema_update_providers_;
  }
  int failure = 0;
  for (auto& provider : providers) {
    try {
      if (!provider(this, schema_id)) {
        ++failure;
        LOG(ERROR) << "Schema update provider failed for '" << schema_id
                   << "'.";
      }
    } catch (const std::exception& ex) {
      ++failure;
      LOG(ERROR) << "Error in schema update provider for '" << schema_id
                 << "': " << ex.what();
    } catch (...) {
      ++failure;
      LOG(ERROR) << "Unknown error in schema update provider for '" << schema_id
                 << "'.";
    }
  }
  return failure;
}

bool Deployer::Run() {
  LOG(INFO) << "running deployment tasks:";
  message_sink_("deploy", "start");
  int success = 0;
  int failure = 0;
  bool providers_invoked = false;
  bool providers_ok = true;
  bool defer_notification = false;
  do {
    while (auto task = NextTask()) {
      try {
        if (task->Run(this))
          ++success;
        else
          ++failure;
      } catch (const std::exception& ex) {
        ++failure;
        LOG(ERROR) << "Error deploying: " << ex.what();
      }
      // boost::this_thread::interruption_point();
    }
    if (!providers_invoked) {
      providers_invoked = true;
      if (maintenance_mode_ && failure == 0) {
        providers_ok = InvokeDeployTaskProviders() == 0;
        defer_notification = true;
      }
    }
    // Do not notify the frontend while tasks scheduled by a provider are
    // still waiting to run.
    if (defer_notification && HasPendingTasks())
      continue;
    bool deployment_ok = failure == 0 && providers_ok;
    LOG(INFO) << success + failure << " tasks ran: " << success << " success, "
              << failure << " failure.";
    message_sink_("deploy", deployment_ok ? "success" : "failure");
    // new tasks could have been enqueued while we were sending the message.
    // before quitting, double check if there is nothing left to do.
  } while (HasPendingTasks());
  return failure == 0 && providers_ok;
}

bool Deployer::StartWork(bool maintenance_mode) {
  if (IsWorking()) {
    LOG(WARNING) << "a work thread is already running.";
    return false;
  }
  maintenance_mode_ = maintenance_mode;
  if (pending_tasks_.empty()) {
    return false;
  }
#ifdef RIME_NO_THREADING
  LOG(INFO) << "running " << pending_tasks_.size() << " tasks in main thread.";
  return Run();
#else
  LOG(INFO) << "starting work thread for " << pending_tasks_.size()
            << " tasks.";
  work_ = std::async(std::launch::async, [this] { Run(); });
  return work_.valid();
#endif
}

bool Deployer::StartMaintenance() {
  return StartWork(true);
}

bool Deployer::IsWorking() {
  if (!work_.valid())
    return false;
  auto status = work_.wait_for(std::chrono::milliseconds(0));
  return status != std::future_status::ready;
}

bool Deployer::IsMaintenanceMode() {
  return maintenance_mode_ && IsWorking();
}

void Deployer::JoinWorkThread() {
  if (work_.valid())
    work_.get();
}

void Deployer::JoinMaintenanceThread() {
  JoinWorkThread();
}

path Deployer::user_data_sync_dir() const {
  return sync_dir / user_id;
}

}  // namespace rime
