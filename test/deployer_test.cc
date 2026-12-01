//
// Copyright RIME Developers
// Distributed under the BSD License
//

#include <gtest/gtest.h>
#include <any>
#include <string>
#include <vector>
#include <rime/component.h>
#include <rime/deployer.h>
#include <rime/registry.h>

using namespace rime;

namespace {

vector<string> g_events;

class RecordingTask : public DeploymentTask {
 public:
  explicit RecordingTask(TaskInitializer arg = {}) {
    if (arg.has_value()) {
      if (const auto* name = std::any_cast<string>(&arg))
        name_ = *name;
    }
  }

  bool Run(Deployer*) override {
    g_events.push_back(name_.empty() ? "task" : name_);
    return true;
  }

 private:
  string name_;
};

class FailingTask : public DeploymentTask {
 public:
  explicit FailingTask(TaskInitializer = {}) {}

  bool Run(Deployer*) override {
    g_events.push_back("failing_task");
    return false;
  }
};

void RecordNotifications(Deployer* deployer) {
  deployer->message_sink().connect([](const string& type, const string& value) {
    g_events.push_back(type + "/" + value);
  });
}

class DeployerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    g_events.clear();
    Registry::instance().Register("test_recording_task",
                                  new Component<RecordingTask>);
    Registry::instance().Register("test_failing_task",
                                  new Component<FailingTask>);
  }

  void TearDown() override {
    Registry::instance().Unregister("test_recording_task");
    Registry::instance().Unregister("test_failing_task");
    g_events.clear();
  }
};

}  // namespace

TEST_F(DeployerTest, ProviderRunsAfterCoreTasksBeforeNotification) {
  Deployer deployer;
  RecordNotifications(&deployer);

  ASSERT_TRUE(deployer.AddDeployTaskProvider([](Deployer* d) {
    g_events.push_back("provider");
    return d->ScheduleTask("test_recording_task", string("plugin_task"));
  }));
  ASSERT_TRUE(
      deployer.ScheduleTask("test_recording_task", string("core_task")));
  ASSERT_TRUE(deployer.StartMaintenance());
  deployer.JoinMaintenanceThread();

  vector<string> expected = {
      "deploy/start", "core_task", "provider", "plugin_task", "deploy/success",
  };
  EXPECT_EQ(expected, g_events);
}

TEST_F(DeployerTest, ProviderSkippedWhenCoreTaskFails) {
  Deployer deployer;
  RecordNotifications(&deployer);

  bool provider_called = false;
  ASSERT_TRUE(deployer.AddDeployTaskProvider([&](Deployer*) {
    provider_called = true;
    return true;
  }));
  ASSERT_TRUE(deployer.ScheduleTask("test_failing_task"));
  ASSERT_TRUE(deployer.StartMaintenance());
  deployer.JoinMaintenanceThread();

  EXPECT_FALSE(provider_called);
  vector<string> expected = {
      "deploy/start",
      "failing_task",
      "deploy/failure",
  };
  EXPECT_EQ(expected, g_events);
}

TEST_F(DeployerTest, PluginTaskFailureFailsDeployment) {
  Deployer deployer;
  RecordNotifications(&deployer);

  ASSERT_TRUE(deployer.AddDeployTaskProvider([](Deployer* d) {
    g_events.push_back("provider");
    return d->ScheduleTask("test_failing_task");
  }));
  ASSERT_TRUE(
      deployer.ScheduleTask("test_recording_task", string("core_task")));
  ASSERT_TRUE(deployer.StartMaintenance());
  deployer.JoinMaintenanceThread();

  vector<string> expected = {
      "deploy/start", "core_task", "provider", "failing_task", "deploy/failure",
  };
  EXPECT_EQ(expected, g_events);
}

TEST_F(DeployerTest, ProviderFailureFailsDeployment) {
  Deployer deployer;
  RecordNotifications(&deployer);

  ASSERT_TRUE(deployer.AddDeployTaskProvider([](Deployer*) {
    g_events.push_back("provider_failed");
    return false;
  }));
  ASSERT_TRUE(
      deployer.ScheduleTask("test_recording_task", string("core_task")));
  ASSERT_TRUE(deployer.StartMaintenance());
  deployer.JoinMaintenanceThread();

  vector<string> expected = {
      "deploy/start",
      "core_task",
      "provider_failed",
      "deploy/failure",
  };
  EXPECT_EQ(expected, g_events);
}

TEST_F(DeployerTest, ProvidersRunInRegistrationOrder) {
  Deployer deployer;
  RecordNotifications(&deployer);

  ASSERT_TRUE(deployer.AddDeployTaskProvider([](Deployer*) {
    g_events.push_back("provider_a");
    return true;
  }));
  ASSERT_TRUE(deployer.AddDeployTaskProvider([](Deployer*) {
    g_events.push_back("provider_b");
    return true;
  }));
  ASSERT_TRUE(
      deployer.ScheduleTask("test_recording_task", string("core_task")));
  ASSERT_TRUE(deployer.StartMaintenance());
  deployer.JoinMaintenanceThread();

  vector<string> expected = {
      "deploy/start", "core_task", "provider_a", "provider_b", "deploy/success",
  };
  EXPECT_EQ(expected, g_events);
}

TEST_F(DeployerTest, ProviderNotInvokedForRegularWork) {
  Deployer deployer;
  RecordNotifications(&deployer);

  bool provider_called = false;
  ASSERT_TRUE(deployer.AddDeployTaskProvider([&](Deployer*) {
    provider_called = true;
    return true;
  }));
  ASSERT_TRUE(
      deployer.ScheduleTask("test_recording_task", string("core_task")));
  ASSERT_TRUE(deployer.StartWork(false));
  deployer.JoinWorkThread();

  EXPECT_FALSE(provider_called);
  vector<string> expected = {
      "deploy/start",
      "core_task",
      "deploy/success",
  };
  EXPECT_EQ(expected, g_events);
}
