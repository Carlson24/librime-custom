# Deployment task hooks

Plugins can participate in the maintenance deployment without modifying the
core deployment pipeline. The hook runs after all regular deployment tasks
have succeeded and before the final `deploy` notification is sent to the
frontend.

## Lifecycle

```text
deploy/start
  -> regular deployment tasks
  -> if all succeeded:
       -> plugin deploy task providers
       -> tasks scheduled by those providers
  -> deploy/success or deploy/failure
```

A provider is skipped when a regular task fails. Plugin tasks are part of the
same deployment: the frontend only receives `deploy/success` after they finish.
If a provider or one of its tasks fails, the final message is `deploy/failure`.

## C API

```c
typedef Bool (*RimeDeployTaskProvider)(void* context);

// RimeApi
Bool (*add_deploy_task_provider)(RimeDeployTaskProvider provider,
                                 void* context);
Bool (*schedule_task)(const char* task_name);
```

`add_deploy_task_provider()` registers a provider. Multiple providers are
called in registration order. `schedule_task()` appends a task component by
name to the current deployment; it is normally called from inside a provider.

## C++ plugin example

```cpp
#include <rime/component.h>
#include <rime/deployer.h>
#include <rime/registry.h>
#include <rime_api.h>

class MyDeployTask : public rime::DeploymentTask {
 public:
  MyDeployTask(rime::TaskInitializer = {}) {}
  bool Run(rime::Deployer*) override {
    // build or update plugin data
    return true;
  }
};

static Bool MyDeployProvider(void* /*context*/) {
  return rime_get_api()->schedule_task("my_plugin_deploy_task");
}

static void rime_myplugin_initialize() {
  rime::Registry::instance().Register(
      "my_plugin_deploy_task",
      new rime::Component<MyDeployTask>);

  rime_get_api()->add_deploy_task_provider(MyDeployProvider, nullptr);
}
```

With the C++ interface, a provider can also use `Deployer::ScheduleTask()`
directly, which supports task arguments:

```cpp
static bool MyCppProvider(rime::Deployer* deployer) {
  return deployer->ScheduleTask("my_plugin_deploy_task", my_arguments);
}
```

## Schema update hooks

A separate hook runs after a single schema has been successfully updated. It
also applies to direct `deploy_schema` and `prebuild` calls, which do not run
the maintenance deploy task providers.

```text
schema_update
  -> update schema config
  -> compile dictionary (if needed)
  -> schema update providers
  -> task succeeds or fails
```

Providers receive the schema id and run in registration order. Returning
`false` fails the schema update. For schemas that require no dictionary, the
providers still run before the task reports success.

```c
typedef Bool (*RimeSchemaUpdateProvider)(void* context,
                                         const char* schema_id);

// RimeApi
Bool (*add_schema_update_provider)(RimeSchemaUpdateProvider provider,
                                   void* context);
```

```cpp
static Bool MySchemaUpdateProvider(void* /*context*/, const char* schema_id) {
  return update_plugin_resources_for_schema(schema_id);
}

rime_get_api()->add_schema_update_provider(MySchemaUpdateProvider, nullptr);
```

## Notes

- Providers run on the deployment worker thread. Keep them short and do not
  block the thread.
- The `context` passed to `add_deploy_task_provider()` or
  `add_schema_update_provider()` must remain valid until `RimeFinalize()`,
  which clears all providers.
- The `schema_id` passed to a schema update provider is only valid for the
  duration of the call.
- The C API only schedules tasks without arguments. Use the C++ interface when
  a task needs a `TaskInitializer`.
- Deploy task providers only apply to maintenance deployments
  (`start_maintenance`, `sync_user_data`). Direct calls such as `deploy`,
  `deploy_schema` and `deploy_config_file` do not emit `deploy` notifications
  and do not run deploy task providers.
- Schema update providers run for every successful `schema_update`, including
  direct `deploy_schema` and `prebuild` calls, but not for the workspace
  update phase of maintenance deployments.
- External plugins must be loaded before maintenance starts. Frontends
  normally do this during `RimeInitialize()`.
