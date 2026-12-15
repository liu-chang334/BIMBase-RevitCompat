# 构建宿主即可获得初始用例。宿主本身不会静态引用 ApiTests.dll。
set(host_args)
if(BIMBASE_INSTALL_DIR)
    list(APPEND host_args "-p:BIMBASE_INSTALL_DIR=${BIMBASE_INSTALL_DIR}")
endif()
bimbase_add_managed_library(ApiTestHost
    DEPENDS ApiTests
    BUILD_ARGS ${host_args}
    SOURCES TestApplication.cs TestCommands.cs TestCatalog.cs TestRunner.cs TestDialog.cs)
