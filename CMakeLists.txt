cmake_minimum_required(VERSION 4.0)
project(Starter CXX)


build_application(
    SOURCES
    application.cpp

    PACKAGES
    glfw3
    Vulkan
    glm
    stb
    imguidocking
    tinyobjloader
    vulkan-cpp

    LINK_PACKAGES
    glfw
    Vulkan::Vulkan
    glm::glm
    stb::stb
    imguidocking::imguidocking
    tinyobjloader
    vulkan-cpp
)
