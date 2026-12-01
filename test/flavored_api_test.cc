#include <gtest/gtest.h>

// Must follow gtest (which declares Bool()) and precede the API headers.
#include <rime_api_stdbool.h>

#include <rime_api.h>
#include <rime_levers_api.h>

#include <rime/service.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

TEST(RimeApiStdboolTest, GetContext) {
  RIME_FLAVORED(RimeApi)* rime = RIME_FLAVORED(rime_get_api)();
  ASSERT_TRUE(bool(rime));

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, create_session));
  RimeSessionId test_session = rime->create_session();
  ASSERT_NE(0, test_session);

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, get_context));
  RIME_STRUCT(RIME_FLAVORED(RimeContext), ctx);
  ASSERT_TRUE(rime->get_context(test_session, &ctx));
  ASSERT_EQ(0, ctx.menu.num_candidates);

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, get_status));
  RIME_STRUCT(RIME_FLAVORED(RimeStatus), status);
  ASSERT_TRUE(rime->get_status(test_session, &status));
  ASSERT_FALSE(status.is_composing);

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, free_status));
  ASSERT_TRUE(rime->free_status(&status));
}

TEST(RimeApiStdboolTest, DeployTaskHookApi) {
  RIME_FLAVORED(RimeApi)* rime = RIME_FLAVORED(rime_get_api)();
  ASSERT_TRUE(bool(rime));

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, add_deploy_task_provider));
  ASSERT_TRUE(RIME_API_AVAILABLE(rime, schedule_task));
  ASSERT_TRUE(RIME_API_AVAILABLE(rime, add_schema_update_provider));

  EXPECT_FALSE(rime->add_deploy_task_provider(nullptr, nullptr));
  EXPECT_FALSE(rime->schedule_task(nullptr));
  EXPECT_FALSE(rime->add_schema_update_provider(nullptr, nullptr));
}

namespace {

struct SchemaUpdateContext {
  std::string expected_id;
  bool called = false;
  bool id_matches = false;
};

Bool RecordSchemaUpdate(void* context, const char* schema_id) {
  auto* state = static_cast<SchemaUpdateContext*>(context);
  state->called = true;
  state->id_matches = schema_id && state->expected_id == schema_id;
  return True;
}

struct SchemaUpdateApiGuard {
  explicit SchemaUpdateApiGuard(std::filesystem::path file)
      : schema_file(std::move(file)) {}
  ~SchemaUpdateApiGuard() {
    rime::Service::instance().deployer().ClearSchemaUpdateProviders();
    std::error_code ec;
    std::filesystem::remove(schema_file, ec);
  }
  std::filesystem::path schema_file;
};

}  // namespace

TEST(RimeApiStdboolTest, SchemaUpdateHookApi) {
  RIME_FLAVORED(RimeApi)* rime = RIME_FLAVORED(rime_get_api)();
  ASSERT_TRUE(bool(rime));

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, add_schema_update_provider));
  EXPECT_FALSE(rime->add_schema_update_provider(nullptr, nullptr));

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, deployer_initialize));
  rime->deployer_initialize(nullptr);

  const std::string schema_id = "capi_schema_update_hook_test";
  const std::filesystem::path schema_file = schema_id + ".schema.yaml";
  SchemaUpdateApiGuard guard(schema_file);
  {
    std::ofstream out(schema_file);
    out << "schema:\n"
        << "  schema_id: " << schema_id << "\n"
        << "  name: " << schema_id << "\n"
        << "__build_info:\n"
        << "  timestamps: {}\n";
  }

  SchemaUpdateContext context;
  context.expected_id = schema_id;
  ASSERT_TRUE(rime->add_schema_update_provider(RecordSchemaUpdate, &context));

  ASSERT_TRUE(RIME_API_AVAILABLE(rime, deploy_schema));
  EXPECT_TRUE(rime->deploy_schema(schema_file.string().c_str()));
  EXPECT_TRUE(context.called);
  EXPECT_TRUE(context.id_matches);
}

TEST(RimeLeversApiStdboolTest, CustomSettings) {
  RIME_FLAVORED(RimeApi)* rime = RIME_FLAVORED(rime_get_api)();
  RimeModule* module = rime->find_module("levers_stdbool");
  ASSERT_TRUE(bool(module));
  RIME_FLAVORED(RimeLeversApi)* levers =
      (RIME_FLAVORED(RimeLeversApi)*)module->get_api();
  ASSERT_TRUE(bool(levers));

  ASSERT_TRUE(RIME_API_AVAILABLE(levers, custom_settings_init));
  RimeCustomSettings* custom_settings =
      levers->custom_settings_init("flavored_api_test", "rime_test");
  ASSERT_TRUE(bool(custom_settings));

  ASSERT_TRUE(RIME_API_AVAILABLE(levers, customize_bool));
  ASSERT_TRUE(levers->customize_bool(custom_settings, "test_key", true));

  levers->custom_settings_destroy(custom_settings);
}
