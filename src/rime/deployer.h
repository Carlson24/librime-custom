//
// Copyright RIME Developers
// Distributed under the BSD License
//
// 2011-12-01 GONG Chen <chen.sst@gmail.com>
//
#ifndef RIME_DEPLOYER_H_
#define RIME_DEPLOYER_H_

#include <any>
#include <functional>
#include <future>
#include <mutex>
#include <queue>

#include <rime/common.h>
#include <rime/component.h>
#include <rime/messenger.h>

namespace rime {

class Deployer;
class SchemaUpdate;

using TaskInitializer = std::any;

class DeploymentTask : public Class<DeploymentTask, TaskInitializer> {
 public:
  DeploymentTask() = default;
  virtual ~DeploymentTask() = default;

  virtual bool Run(Deployer* deployer) = 0;
};

class Deployer : public Messenger {
 public:
  using DeployTaskProvider = std::function<bool(Deployer*)>;
  using SchemaUpdateProvider =
      std::function<bool(Deployer*, const string& schema_id)>;

  // read-only access after library initialization {
  path shared_data_dir;
  path user_data_dir;
  path prebuilt_data_dir;
  path staging_dir;
  path sync_dir;
  string user_id;
  string distribution_name;
  string distribution_code_name;
  string distribution_version;
  string app_name;
  bool backup_config_files;
  // }

  RIME_DLL Deployer();
  RIME_DLL ~Deployer();

  RIME_DLL bool RunTask(const string& task_name,
                        TaskInitializer arg = TaskInitializer());
  RIME_DLL bool ScheduleTask(const string& task_name,
                             TaskInitializer arg = TaskInitializer());
  void ScheduleTask(an<DeploymentTask> task);
  an<DeploymentTask> NextTask();
  bool HasPendingTasks();

  bool Run();
  RIME_DLL bool StartWork(bool maintenance_mode = false);
  RIME_DLL bool StartMaintenance();
  bool IsWorking();
  bool IsMaintenanceMode();
  // the following two methods equally wait until all threads are joined
  RIME_DLL void JoinWorkThread();
  RIME_DLL void JoinMaintenanceThread();

  // Deployment completion hooks. Providers are called after all regular
  // deployment tasks have succeeded and before the final deploy notification.
  // A provider may schedule additional tasks for the current deployment.
  RIME_DLL bool AddDeployTaskProvider(DeployTaskProvider provider);
  RIME_DLL void ClearDeployTaskProviders();

  // Schema update hooks. Providers are called after a single schema has been
  // successfully updated, including a non-maintenance deploy_schema. They run
  // before SchemaUpdate reports success; returning false fails the update.
  RIME_DLL bool AddSchemaUpdateProvider(SchemaUpdateProvider provider);
  RIME_DLL void ClearSchemaUpdateProviders();

  path user_data_sync_dir() const;

 private:
  friend class SchemaUpdate;

  int InvokeDeployTaskProviders();
  int InvokeSchemaUpdateProviders(const string& schema_id);

  std::queue<of<DeploymentTask>> pending_tasks_;
  vector<DeployTaskProvider> deploy_task_providers_;
  vector<SchemaUpdateProvider> schema_update_providers_;
  std::mutex mutex_;
  std::future<void> work_;
  bool maintenance_mode_ = false;
};

}  // namespace rime

#endif  // RIME_DEPLOYER_H_
