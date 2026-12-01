//
// Copyright RIME Developers
// Distributed under the BSD License
//

#include <gtest/gtest.h>

#include <rime/component.h>
#include <rime/deployer.h>
#include <rime/lever/deployment_tasks.h>

#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "rime/config/config_component.h"
#include "rime/registry.h"

namespace fs = std::filesystem;
using namespace rime;

class RimeDeploymentTasksTest : public ::testing::Test {
 protected:
  RimeDeploymentTasksTest() = default;

  void CleanUp() {
    std::error_code ec;
    fs::remove("installation.yaml", ec);
  }
  void SetUp() override { CleanUp(); }
  void TearDown() override { CleanUp(); }
};

TEST_F(RimeDeploymentTasksTest, InstallationUpdate) {
  Registry& r = Registry::instance();
  r.Register("installation_update", new Component<InstallationUpdate>);
  // initialization
  string sync_dir;
  {
    rime::Deployer deployer;
    deployer.distribution_code_name = "rime-test";
    deployer.distribution_name = "rime-test";
    deployer.distribution_version = "1.0.0";
    EXPECT_TRUE(
        deployer.RunTask("installation_update", rime::TaskInitializer()));
    Config config;
    EXPECT_TRUE(config.LoadFromFile(path("installation.yaml")));
    EXPECT_EQ(config["distribution_code_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_version"].ToString(), "1.0.0");
    EXPECT_TRUE(config.HasKey("backup_config_files"));
    EXPECT_TRUE(config.HasKey("install_time"));
    EXPECT_TRUE(config.HasKey("installation_id"));
    EXPECT_TRUE(config.HasKey("rime_version"));
    EXPECT_TRUE(config.HasKey("sync_dir"));
    sync_dir = config["sync_dir"].ToString();
    EXPECT_EQ(path(sync_dir), path(".") / "sync");
    EXPECT_FALSE(config.HasKey("update_time"));
  }
  // update
  string update_time;
  {
    rime::Deployer deployer;
    deployer.distribution_code_name = "rime-test";
    deployer.distribution_name = "rime-test";
    deployer.distribution_version = "2.0.0";
    EXPECT_TRUE(
        deployer.RunTask("installation_update", rime::TaskInitializer()));
    Config config;
    EXPECT_TRUE(config.LoadFromFile(path("installation.yaml")));
    EXPECT_EQ(config["distribution_code_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_version"].ToString(), "2.0.0");
    EXPECT_TRUE(config.HasKey("backup_config_files"));
    EXPECT_TRUE(config.HasKey("install_time"));
    EXPECT_TRUE(config.HasKey("installation_id"));
    EXPECT_TRUE(config.HasKey("rime_version"));
    EXPECT_TRUE(config.HasKey("sync_dir"));
    EXPECT_EQ(config["sync_dir"].ToString(), sync_dir);
    EXPECT_TRUE(config.HasKey("update_time"));
    update_time = config["update_time"].ToString();
    EXPECT_TRUE(!update_time.empty());
  }
  // no update
  {
    rime::Deployer deployer;
    deployer.distribution_code_name = "rime-test";
    deployer.distribution_name = "rime-test";
    deployer.distribution_version = "2.0.0";
    EXPECT_TRUE(
        deployer.RunTask("installation_update", rime::TaskInitializer()));
    Config config;
    EXPECT_TRUE(config.LoadFromFile(path("installation.yaml")));
    EXPECT_EQ(config["update_time"].ToString(), update_time);
    EXPECT_TRUE(config.HasKey("sync_dir"));
    EXPECT_EQ(config["sync_dir"].ToString(), sync_dir);
  }
}

namespace {

path WriteSchemaWithBuildInfo(const string& schema_id) {
  const path file(schema_id + ".schema.yaml");
  std::ofstream out(file.string());
  out << "schema:\n"
      << "  schema_id: " << schema_id << "\n"
      << "  name: " << schema_id << "\n"
      << "__build_info:\n"
      << "  timestamps: {}\n";
  return file;
}

struct SchemaFileGuard {
  explicit SchemaFileGuard(string id) : schema_id(std::move(id)) {}
  ~SchemaFileGuard() {
    std::error_code ec;
    fs::remove(path(schema_id + ".schema.yaml"), ec);
  }
  string schema_id;
};

}  // namespace

TEST_F(RimeDeploymentTasksTest, SchemaUpdateProvidersRunInOrder) {
  const string schema_id = "schema_update_provider_order_test";
  SchemaFileGuard guard(schema_id);
  const path schema_file = WriteSchemaWithBuildInfo(schema_id);
  Deployer deployer;
  deployer.shared_data_dir = deployer.user_data_dir = path(".");
  deployer.prebuilt_data_dir = deployer.staging_dir = path(".");

  vector<string> calls;
  ASSERT_TRUE(
      deployer.AddSchemaUpdateProvider([&](Deployer*, const string& id) {
        calls.push_back("first:" + id);
        return true;
      }));
  ASSERT_TRUE(
      deployer.AddSchemaUpdateProvider([&](Deployer*, const string& id) {
        calls.push_back("second:" + id);
        return true;
      }));

  SchemaUpdate task(schema_file);
  EXPECT_TRUE(task.Run(&deployer));
  EXPECT_EQ((vector<string>{"first:" + schema_id, "second:" + schema_id}),
            calls);
}

TEST_F(RimeDeploymentTasksTest, SchemaUpdateProviderFailureFailsTask) {
  const string schema_id = "schema_update_provider_failure_test";
  SchemaFileGuard guard(schema_id);
  const path schema_file = WriteSchemaWithBuildInfo(schema_id);
  Deployer deployer;
  deployer.shared_data_dir = deployer.user_data_dir = path(".");
  deployer.prebuilt_data_dir = deployer.staging_dir = path(".");

  bool called = false;
  ASSERT_TRUE(
      deployer.AddSchemaUpdateProvider([&](Deployer*, const string& id) {
        called = true;
        EXPECT_EQ(schema_id, id);
        return false;
      }));

  SchemaUpdate task(schema_file);
  EXPECT_FALSE(task.Run(&deployer));
  EXPECT_TRUE(called);
}

TEST_F(RimeDeploymentTasksTest, ClearSchemaUpdateProviders) {
  const string schema_id = "schema_update_provider_clear_test";
  SchemaFileGuard guard(schema_id);
  const path schema_file = WriteSchemaWithBuildInfo(schema_id);
  Deployer deployer;
  deployer.shared_data_dir = deployer.user_data_dir = path(".");
  deployer.prebuilt_data_dir = deployer.staging_dir = path(".");

  bool called = false;
  ASSERT_TRUE(deployer.AddSchemaUpdateProvider([&](Deployer*, const string&) {
    called = true;
    return true;
  }));
  deployer.ClearSchemaUpdateProviders();

  SchemaUpdate task(schema_file);
  EXPECT_TRUE(task.Run(&deployer));
  EXPECT_FALSE(called);
}

TEST_F(RimeDeploymentTasksTest, InstallationUpdateRecover) {
  Registry& r = Registry::instance();
  r.Register("installation_update", new Component<InstallationUpdate>);
  // write a corrupted installation.yaml
  {
    std::ofstream fout("installation.yaml");
    fout << "|\n  abc";  // root node is a scalar
    fout.close();
    Config config;
    config.LoadFromFile(path("installation.yaml"));
    EXPECT_TRUE(config.IsValue(""));
  }
  {
    rime::Deployer deployer;
    deployer.distribution_code_name = "rime-test";
    deployer.distribution_name = "rime-test";
    deployer.distribution_version = "2.0.0";
    EXPECT_TRUE(
        deployer.RunTask("installation_update", rime::TaskInitializer()));
    Config config;
    EXPECT_TRUE(config.LoadFromFile(path("installation.yaml")));
    EXPECT_TRUE(config.LoadFromFile(path("installation.yaml")));
    EXPECT_EQ(config["distribution_code_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_name"].ToString(), "rime-test");
    EXPECT_EQ(config["distribution_version"].ToString(), "2.0.0");
    EXPECT_TRUE(config.HasKey("backup_config_files"));
    EXPECT_TRUE(config.HasKey("install_time"));
    EXPECT_TRUE(config.HasKey("installation_id"));
    EXPECT_TRUE(config.HasKey("rime_version"));
    EXPECT_TRUE(config.HasKey("sync_dir"));
    EXPECT_FALSE(config.HasKey("update_time"));  // as if it is newly installed
  }
}
