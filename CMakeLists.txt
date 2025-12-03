cmake_minimum_required(VERSION 3.16)
project(VulkanTest)

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找Vulkan和GLFW
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

# 包含目录
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/includes
    ${Vulkan_INCLUDE_DIRS}
)

# 源文件
set(SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ComputeShaderApplication.cpp
)

# 可执行文件
add_executable(vulkantest ${SOURCES})

# 链接库
target_link_libraries(vulkantest
    ${Vulkan_LIBRARIES}
    glfw
)

# 添加平台特定的库链接和Vulkan扩展
if(WIN32)
    # Windows特定设置
    target_link_libraries(vulkantest
        user32
        gdi32
        shell32
    )
    target_compile_definitions(vulkantest PRIVATE VK_USE_PLATFORM_WIN32_KHR)
elseif(UNIX)
    # Linux特定设置
    target_link_libraries(vulkantest X11)
    target_compile_definitions(vulkantest PRIVATE VK_USE_PLATFORM_XLIB_KHR)
endif()

# 编译着色器的自定义命令
set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders)
set(SPIRV_DIR ${CMAKE_BINARY_DIR}/shaders)

# 确保SPIRV目录存在
file(MAKE_DIRECTORY ${SPIRV_DIR})

# 着色器文件列表
set(SHADERS
    ${SHADER_DIR}/vert_shader.vert
    ${SHADER_DIR}/frag_gbuffer.frag
    ${SHADER_DIR}/frag_present.frag
    ${SHADER_DIR}/geom_shader.geom
    ${SHADER_DIR}/comp_shader.comp
)

# 设置glslangValidator路径
set(GLSLANG_VALIDATOR ${CMAKE_CURRENT_SOURCE_DIR}/bin/glslangValidator)

# 编译每个着色器
foreach(SHADER ${SHADERS})
    get_filename_component(FILENAME ${SHADER} NAME_WE)
    get_filename_component(EXTENSION ${SHADER} LAST_EXT)
    set(SPIRV_OUTPUT ${SPIRV_DIR}/${FILENAME}.spv)
    
    # 添加自定义命令
    add_custom_command(
        OUTPUT ${SPIRV_OUTPUT}
        COMMAND ${GLSLANG_VALIDATOR} -V -g ${SHADER} -o ${SPIRV_OUTPUT}
        DEPENDS ${SHADER}
        COMMENT "Compiling ${SHADER} to ${SPIRV_OUTPUT}"
    )
    
    # 添加到依赖列表
    list(APPEND SPIRV_FILES ${SPIRV_OUTPUT})
endforeach()

# 创建自定义目标
add_custom_target(Shaders ALL DEPENDS ${SPIRV_FILES})

# 确保可执行文件依赖着色器
add_dependencies(vulkantest Shaders)