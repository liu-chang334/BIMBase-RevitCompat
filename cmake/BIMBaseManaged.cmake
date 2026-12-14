# 互操作层与测试插件共用构建命令。目标名、csproj 文件名和输出 DLL 名一致。
function(bimbase_add_managed_library target)
    cmake_parse_arguments(ARG "" "" "DEPENDS;SOURCES;BUILD_ARGS" ${ARGN})
    find_program(DOTNET_EXECUTABLE dotnet REQUIRED)
    # include() 不改变源码目录。项目和源文件相对于调用本函数的配置文件定位。
    set(project_file "${CMAKE_CURRENT_LIST_DIR}/${target}.csproj")
    set(project_sources)
    foreach(source IN LISTS ARG_SOURCES)
        cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}" NORMALIZE)
        list(APPEND project_sources "${source}")
    endforeach()

    add_custom_target(${target} ALL
        COMMAND "${CMAKE_COMMAND}" -E env
            "DOTNET_CLI_UI_LANGUAGE=zh-CN" "DOTNET_CLI_FORCE_UTF8_ENCODING=1"
            "${DOTNET_EXECUTABLE}" build "${project_file}"
            "-p:InteropTargetFramework=${INTEROP_TARGET_FRAMEWORK}" ${ARG_BUILD_ARGS}
            --configuration "$<CONFIG>" --artifacts-path "${CMAKE_BINARY_DIR}/dotnet"
            --output "$<TARGET_FILE_DIR:BIMBase.Revit.Native>"
        SOURCES "${project_file}" ${project_sources}
        VERBATIM)
    add_dependencies(${target} ${ARG_DEPENDS})
    # 使 Visual Studio 的 MSBuild 按 UTF-8 读取 dotnet 的中文输出。
    set_property(TARGET ${target} PROPERTY VS_GLOBAL_ForceImportAfterCppProps
        "${PROJECT_SOURCE_DIR}/cmake/DotNetUtf8.props")
endfunction()

# 使用同一份已构建的 Interop。并行生成多个测试插件时，避免重复编译依赖。
function(bimbase_add_example target)
    set(host_args)
    if(BIMBASE_INSTALL_DIR)
        list(APPEND host_args "-p:BIMBASE_INSTALL_DIR=${BIMBASE_INSTALL_DIR}")
    endif()
    bimbase_add_managed_library(${target}
        DEPENDS BIMBase.Revit.Interop
        BUILD_ARGS "-p:BIMBaseInteropAssembly=$<TARGET_FILE_DIR:BIMBase.Revit.Native>/BIMBase.Revit.Interop.dll"
                   ${host_args}
        SOURCES "${CMAKE_CURRENT_LIST_FILE}" "${PROJECT_SOURCE_DIR}/examples/Directory.Build.props" ${ARGN})
    set_property(TARGET ${target} PROPERTY FOLDER "examples")
endfunction()
