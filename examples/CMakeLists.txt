set(BIMBASE_INSTALL_DIR "$ENV{BIMBASE_INSTALL_DIR}" CACHE PATH "BIMBase KIT installation containing PLATFORM")

# 每个测试插件在这里登记一行，具体构建配置放在各自目录下的 .cmake 文件中。
include(CreateBeamsColumnsBraces/CreateBeamsColumnsBraces.cmake)
