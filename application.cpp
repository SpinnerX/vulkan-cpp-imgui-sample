#define GLFW_INCLUDE_VULKAN
#if _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <vulkan/vulkan.h>
#else
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#endif

#include <array>
#include <print>
#include <span>
#include <filesystem>
import vk;

#include <chrono>
#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

// loading tinyobjloader library here
#include <tiny_obj_loader.h>
#include <array>

#include <imgui.h>
#include <imgui/backends/imgui_impl_glfw.h>
#include <imgui/backends/imgui_impl_vulkan.h>

static VKAPI_ATTR VkBool32 VKAPI_CALL
debug_callback(
  [[maybe_unused]] VkDebugUtilsMessageSeverityFlagBitsEXT p_message_severity,
  [[maybe_unused]] VkDebugUtilsMessageTypeFlagsEXT p_message_type,
  const VkDebugUtilsMessengerCallbackDataEXT* p_callback_data,
  [[maybe_unused]] void* p_user_data) {
    std::print("validation layer:\t\t{}\n\n", p_callback_data->pMessage);
    return false;
}

std::vector<const char*>
initialize_instance_extensions() {
    std::vector<const char*> extension_names;

    extension_names.emplace_back(VK_KHR_SURFACE_EXTENSION_NAME);

    extension_names.emplace_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    // An additional surface extension needs to be loaded. This extension is
    // platform-specific so needs to be selected based on the platform the
    // example is going to be deployed to. Preprocessor directives are used
    // here to select the correct platform.
#ifdef VK_USE_PLATFORM_WIN32_KHR
    extension_names.emplace_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif
#ifdef VK_USE_PLATFORM_XLIB_KHR
    extensionNames.emplace_back(VK_KHR_XLIB_SURFACE_EXTENSION_NAME);
#endif
#ifdef VK_USE_PLATFORM_XCB_KHR
    extensionNames.emplace_back(VK_KHR_XCB_SURFACE_EXTENSION_NAME);
#endif
#ifdef VK_USE_PLATFORM_ANDROID_KHR
    extensionNames.emplace_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
#endif
#ifdef VK_USE_PLATFORM_WAYLAND_KHR
    extensionNames.emplace_back(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME);
#endif
#ifdef VK_USE_PLATFORM_MACOS_MVK
    extensionNames.emplace_back(VK_MVK_MACOS_SURFACE_EXTENSION_NAME);
#endif
#ifdef USE_PLATFORM_NULLWS
    extensionNames.emplace_back(VK_KHR_DISPLAY_EXTENSION_NAME);
#endif
    return extension_names;
}

struct global_uniform {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

template<typename T, typename... Rest>
void
hash_combine(size_t& seed, const T& v, const Rest&... rest) {
    seed ^= std::hash<T>()(v) + 0x9e3779b9 + (seed << 6) + (seed << 2);
    (hash_combine(seed, rest), ...);
}

namespace std {

    template<>
    struct hash<vk::vertex_input> {
        size_t operator()(const vk::vertex_input& vertex) const {
            size_t seed = 0;
            hash_combine(
              seed, vertex.position, vertex.color, vertex.normals, vertex.uv);
            return seed;
        }
    };
}

// This is how we are going to load a .obj model for this demo
// Example of how you might want to have your own classes for loading
// geometry-meshes
class obj_model {
public:
    obj_model() = default;
    obj_model(const std::filesystem::path& p_filename,
              const VkDevice& p_device,
              const vk::physical_device& p_physical) {
        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;
        std::string warn, err;

        //! @note If we return the constructor then we can check if the mesh
        //! loaded successfully
        //! @note We also receive hints if the loading is successful!
        //! @note Return default constructor automatically returns false means
        //! that mesh will return the boolean as false because it wasnt
        //! successful
        if (!tinyobj::LoadObj(&attrib,
                              &shapes,
                              &materials,
                              &warn,
                              &err,
                              p_filename.string().c_str())) {
            std::println("Could not load model from path {}",
                         p_filename.string());
            m_is_loaded = false;
            return;
        }

        std::vector<vk::vertex_input> vertices;
        std::vector<uint32_t> indices;
        std::unordered_map<vk::vertex_input, uint32_t> unique_vertices{};

        for (const auto& shape : shapes) {
            for (const auto& index : shape.mesh.indices) {
                vk::vertex_input vertex{};

                // vertices.push_back(vertex);
                if (!unique_vertices.contains(vertex)) {
                    unique_vertices[vertex] =
                      static_cast<uint32_t>(vertices.size());
                    vertices.push_back(vertex);
                }

                if (index.vertex_index >= 0) {
                    vertex.position = {
                        attrib.vertices[3 * index.vertex_index + 0],
                        attrib.vertices[3 * index.vertex_index + 1],
                        attrib.vertices[3 * index.vertex_index + 2]
                    };

                    vertex.color = {
                        attrib.colors[3 * index.vertex_index + 0],
                        attrib.colors[3 * index.vertex_index + 1],
                        attrib.colors[3 * index.vertex_index + 2]
                    };
                }

                if (index.normal_index >= 0) {
                    vertex.normals = {
                        attrib.normals[3 * index.normal_index + 0],
                        attrib.normals[3 * index.normal_index + 1],
                        attrib.normals[3 * index.normal_index + 2]
                    };
                }

                if (index.texcoord_index >= 0) {
                    vertex.uv = {
                        attrib.texcoords[2 * index.texcoord_index + 0],
                        1.0f - attrib.texcoords[2 * index.texcoord_index + 1]
                    };
                }

                if (!unique_vertices.contains(vertex)) {
                    unique_vertices[vertex] =
                      static_cast<uint32_t>(vertices.size());
                    vertices.push_back(vertex);
                }

                indices.push_back(unique_vertices[vertex]);
            }
        }
        vk::vertex_params vertex_info = { .phsyical_memory_properties =
                                            p_physical.memory_properties(),
                                          .vertices = vertices };

        vk::index_params index_info = { .phsyical_memory_properties =
                                          p_physical.memory_properties(),
                                        .indices = indices };
        m_vertex_buffer = vk::vertex_buffer(p_device, vertex_info);
        m_index_buffer = vk::index_buffer(p_device, index_info);
        m_is_loaded = true;
    }

    [[nodiscard]] bool loaded() const { return m_is_loaded; }

    void bind(const VkCommandBuffer& p_command) {
        m_vertex_buffer.bind(p_command);
        if (m_index_buffer.size() > 0) {
            m_index_buffer.bind(p_command);
        }
    }

    void draw(const VkCommandBuffer& p_command) {
        if (m_index_buffer.size() > 0) {
            vkCmdDrawIndexed(p_command,
                             static_cast<uint32_t>(m_index_buffer.size()),
                             1,
                             0,
                             0,
                             0);
        }
        else {
            vkCmdDraw(p_command, m_vertex_buffer.size(), 1, 0, 0);
        }
    }

    void destroy() {
        m_vertex_buffer.destroy();
        m_index_buffer.destroy();
    }

private:
    bool m_is_loaded = false;
    vk::vertex_buffer m_vertex_buffer{};
    vk::index_buffer m_index_buffer{};
};

VkDeviceSize
get_alignment(VkDeviceSize p_original_size, VkDeviceSize p_min_ubo_alignment) {
    // Round up originalSize to the nearest multiple of min_ubo_alignment
    VkDeviceSize aligned_size =
      (p_original_size + p_min_ubo_alignment - 1) & ~(p_min_ubo_alignment - 1);
    return aligned_size;
}


/**
* @brief dockspace window using imgui
*/
class dockspace {
public:
    dockspace() = default;

    void fullscreen(bool p_fullscreen) {
        m_fullscreen_enabled = p_fullscreen;
    }

    void dockspace_open(bool p_dockspace_open) {
        m_is_dockspace_open = p_dockspace_open;
    }

    void begin() {
        ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;
        ImGuiWindowFlags window_flags =
        ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;

        if (m_fullscreen_enabled) {
            ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->Pos);
            ImGui::SetNextWindowSize(viewport->Size);
            ImGui::SetNextWindowViewport(viewport->ID);
            window_flags |= ImGuiWindowFlags_NoTitleBar |
                            ImGuiWindowFlags_NoCollapse |
                            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
            window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus |
                            ImGuiWindowFlags_NoNavFocus;
        }

        if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode) {
            window_flags |= ImGuiWindowFlags_NoBackground;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("Dockspace Demo", &m_is_dockspace_open, window_flags);
        ImGui::PopStyleVar();

        // Dockspace
        ImGuiIO& io = ImGui::GetIO();
        if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
            ImGuiID dockspace_id = ImGui::GetID("MyDockspace");
            ImGui::DockSpace(dockspace_id, ImVec2(0.f, 0.f), dockspace_flags);
        }
    }

    void end() {
        ImGui::End();
    }

private:
    bool m_fullscreen_enabled = false;
    bool m_is_dockspace_open = false;
};





static void im_gui_layout_color_modification() {
    auto& colors = ImGui::GetStyle().Colors; // @note Colors is ImVec4

    colors[ImGuiCol_WindowBg] = ImVec4{ 0.1f, 0.105f, 0.11f, 1.0f };

    // Headers
    colors[ImGuiCol_Header] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    colors[ImGuiCol_HeaderHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    colors[ImGuiCol_HeaderActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

    // Buttons
    colors[ImGuiCol_Button] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    colors[ImGuiCol_ButtonHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    colors[ImGuiCol_ButtonActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

    // Frame BG
    colors[ImGuiCol_FrameBg] = ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };
    colors[ImGuiCol_FrameBgHovered] = ImVec4{ 0.3f, 0.305f, 0.31f, 1.0f };
    colors[ImGuiCol_FrameBgActive] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };

    // Tabs
    colors[ImGuiCol_Tab] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    colors[ImGuiCol_TabHovered] = ImVec4{ 0.38f, 0.3805f, 0.381f, 1.0f };
    colors[ImGuiCol_TabActive] = ImVec4{ 0.28f, 0.2805f, 0.281f, 1.0f };
    colors[ImGuiCol_TabUnfocused] = ImVec4{ 0.15f, 0.1505f, 0.15f, 1.0f };
    colors[ImGuiCol_TabUnfocusedActive] =
        ImVec4{ 0.2f, 0.205f, 0.21f, 1.0f };

    // Titles
    colors[ImGuiCol_TitleBg] = ImVec4{ 0.15f, 0.1505f, 0.151f, 1.0f };
    colors[ImGuiCol_TitleBgActive] = ImVec4{ 0.15f, 0.1505f, 0.15f, 1.0f };
    colors[ImGuiCol_TitleBgCollapsed] =
        ImVec4{ 0.1f, 0.150f, 0.951f, 1.0f };
}

/*
class imgui_context {
public:
    imgui_context() = default;

    imgui_context(const VkInstance& p_instance, const VkSwapchainKHR& p_swapchain_ctx, VkRenderPass p_renderpass, uint32_t p_image_size, VkPhysicalDevice p_physical, vk::device p_device, GLFWwindow* p_window_ctx) {
        // m_instance = instance_context::handle();
        m_instance = p_instance;
        m_physical = p_physical;
        m_driver = p_device;

        m_current_swapchain_handler = p_swapchain_ctx;

        // Setting up imgui
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();

        io.ConfigFlags |=
        ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
        // io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable
        // Gamepad Controls
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Enable Docking
        io.ConfigFlags |=
        ImGuiConfigFlags_ViewportsEnable; // Enable Multi-Viewport / Platform
                                            // Windows

        // io.ConfigViewportsNoAutoMerge = true;
        // io.ConfigViewportsNoAutoMerge = true;
        // io.ConfigViewportsNoTaskBarIcon = true;

        // Setup Dear ImGui style
        // ImGui::StyleColorsDark();
        // ImGui::StyleColorsClassic();
        im_gui_layout_color_modification();

        ImGuiStyle& style = ImGui::GetStyle();
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            style.WindowRounding = 0.0f;
            style.Colors[ImGuiCol_WindowBg].w = 1.0f;
        }

        m_viewport_command_buffers.resize(p_image_size);

        for (size_t i = 0; i < m_viewport_command_buffers.size(); i++) {
            ::vk::command_params settings = {
                .levels = ::vk::command_levels::primary,
                // .queue_index = enumerate_swapchain_settings.present_index,
                .queue_index = 0,
                .flags = ::vk::command_pool_flags::reset,
            };
            m_viewport_command_buffers[i] = vk::command_buffer(m_driver.value(), settings);
        }

        // ::vk::descriptor_res
        // m_imgui_descriptor = ::vk::descriptor_resource(m_driver, {});
        // 1: create descriptor pool for IMGUI
        //  the size of the pool is very oversize, but it's copied from imgui
        //  demo itself.
        std::array<VkDescriptorPoolSize, 11> pool_sizes = {
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_SAMPLER, 100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,
                                100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,
                                100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                                100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
                                100 },
            VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 100 }
        };

        VkDescriptorPoolCreateInfo desc_pool_create_info = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .pNext = nullptr,
            .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
            .maxSets = static_cast<uint32_t>(1000 * pool_sizes.size()),
            // .poolSizeCount = (uint32_t)std::size(pool_sizes),
            .poolSizeCount = static_cast<uint32_t>(pool_sizes.size()),
            .pPoolSizes = pool_sizes.data()
        };

        // VkDescriptorPool imgui_pool;
        vk::vk_check(vkCreateDescriptorPool(
                    m_driver.value(), &desc_pool_create_info, nullptr, &m_desc_pool),
                    "vkCreateDescriptorPool");

        create(p_window_ctx,
            p_image_size,
            p_renderpass);
    }

    void create(GLFWwindow* p_window_handler, const uint32_t& p_image_size, const VkRenderPass& p_current_renderpass) {
        ImGui_ImplGlfw_InitForVulkan(p_window_handler, true);
        ImGui_ImplVulkan_InitInfo init_info = {};
        init_info.Instance = m_instance;
        init_info.PhysicalDevice = m_physical;
        init_info.Device = m_driver.value();
        init_info.Queue = m_driver.value().graphics_queue();
        init_info.RenderPass = p_current_renderpass;
        init_info.PipelineCache = nullptr;
        init_info.DescriptorPool = m_desc_pool;
        init_info.MinImageCount = 2;
        init_info.ImageCount = p_image_size;
        init_info.UseDynamicRendering = false;
        init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        ImGui_ImplVulkan_Init(&init_info);
    }

    void begin(const VkCommandBuffer& p_current, const uint32_t& p_frame_index) {
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        m_current_frame_index = p_frame_index;
        m_current = p_current;
    }

    void end() {
        ImGui::Render();

        ImDrawData* draw_data = ImGui::GetDrawData();
        ImGui_ImplVulkan_RenderDrawData(draw_data, m_current);

        ImGuiIO& io = ImGui::GetIO();
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
        }
    }

    [[nodiscard]] vk::command_buffer imgui_active_command() const {
        return m_viewport_command_buffers[m_current_frame_index];
    }

    void destroy() {
        ImGui_ImplVulkan_Shutdown();
        vkDestroyDescriptorPool(m_driver, m_desc_pool, nullptr);

        for (auto& command_buffer : m_viewport_command_buffers) {
            command_buffer.destroy();
        }

        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }

private:
    VkInstance m_instance = nullptr;
    VkPhysicalDevice m_physical = nullptr;
    std::optional<vk::device> m_driver;
    uint32_t m_current_frame_index = 0;
    VkSwapchainKHR m_current_swapchain_handler = nullptr;
    VkDescriptorPool m_desc_pool = nullptr;
    VkCommandBuffer m_current = nullptr;
    std::vector<::vk::command_buffer> m_viewport_command_buffers;
};


*/



void transition_image_layout(VkDevice p_device, VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) {
    // vk::command_buffer commandBuffer = BeginSingleTimeCommands(); // Your helper to start a short-lived buffer

    vk::command_params copy_command_params = {
        .levels = vk::command_levels::primary,
        .queue_index = 0,
        .flags = vk::command_pool_flags::reset,
    };
    vk::command_buffer temp_command_buffer = vk::command_buffer(p_device, copy_command_params);
    
    temp_command_buffer.begin(vk::command_usage::one_time_submit);

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    // Define source and destination access masks based on layout change
    barrier.srcAccessMask = 0; 
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(
        temp_command_buffer,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0, 0, nullptr, 0, nullptr, 1, &barrier
    );

    // EndSingleTimeCommands(commandBuffer); // Submit and wait for idle
    temp_command_buffer.end();

    VkCommandBuffer handle = temp_command_buffer;
    VkSubmitInfo submit_info = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &handle,
    };

    uint32_t queue_family_index = 0;
    uint32_t queue_index = 0;
    VkQueue temp_graphics_queue;
    vkGetDeviceQueue(p_device, queue_family_index, queue_index, &temp_graphics_queue);

    vkQueueSubmit(temp_graphics_queue, 1, &submit_info, nullptr);
    vkQueueWaitIdle(temp_graphics_queue);

    temp_command_buffer.destroy();
}

void transition_image_layout(VkDevice p_device, vk::sample_image& p_image, VkFormat p_format, VkImageLayout p_old, VkImageLayout p_new) {
    vk::command_params copy_command_params = {
        .levels = vk::command_levels::primary,
        .queue_index = 0,
        .flags = vk::command_pool_flags::reset,
    };
    vk::command_buffer temp_command_buffer = vk::command_buffer(p_device, copy_command_params);
    
    temp_command_buffer.begin(vk::command_usage::one_time_submit);

    p_image.memory_barrier(temp_command_buffer, p_format, p_old, p_new);

    temp_command_buffer.end();

    VkCommandBuffer handle = temp_command_buffer;
    VkSubmitInfo submit_info = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &handle,
    };

    uint32_t queue_family_index = 0;
    uint32_t queue_index = 0;
    VkQueue temp_graphics_queue;
    vkGetDeviceQueue(p_device, queue_family_index, queue_index, &temp_graphics_queue);

    vkQueueSubmit(temp_graphics_queue, 1, &submit_info, nullptr);
    vkQueueWaitIdle(temp_graphics_queue);

    temp_command_buffer.destroy();

}




int
main() {
    //! @note Just added the some test code to test the conan-starter setup code
    if (!glfwInit()) {
        std::println("glfwInit could not be initialized!");
        return -1;
    }

    if (!glfwVulkanSupported()) {
        std::println("GLFW: Vulkan is not supported!");
        return -1;
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    int width = 800;
    int height = 600;
    std::string title = "Hello Window";
    GLFWwindow* window =
      glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);

    glfwMakeContextCurrent(window);

    std::array<const char*, 1> validation_layers = {
        "VK_LAYER_KHRONOS_validation",
    };

    // setting up extensions
    std::vector<const char*> global_extensions =
      initialize_instance_extensions();

    vk::debug_message_utility debug_callback_info = {
        // .severity essentially takes in vk::message::verbose,
        // vk::message::warning, vk::message::error
        .severity =
          vk::message::verbose | vk::message::warning | vk::message::error,
        // .message_type essentially takes in vk::debug. Like:
        // vk::debug::general, vk::debug::validation, vk::debug::performance
        .message_type =
          vk::debug::general | vk::debug::validation | vk::debug::performance,
        .callback = debug_callback
    };

    vk::application_params config = {
        .name = "vulkan instance",
        .version = vk::api_version::vk_1_3, // specify to using vulkan 1.3
        .validations =
          validation_layers, // .validation takes in a std::span<const char*>
        .extensions =
          global_extensions // .extensions also takes in std::span<const char*>
    };

    // 1. Setting up vk instance
    vk::instance api_instance(config, debug_callback_info);

    if (api_instance.alive()) {
        std::println("\napi_instance alive and initiated!!!");
    }

    // setting up physical device
    // TODO: Probably enforce the use of
    // vk::enumerate_physical_device({.device_type = vk::physical::discrete})
    vk::physical_enumeration enumerate_devices{
        .device_type = vk::physical_gpu::integrated,
    };
    vk::physical_device physical_device(api_instance, enumerate_devices);

    // selecting depth format
    std::array<vk::format, 3> format_support = {
        // VK_FORMAT_D32_SFLOAT,
        // VK_FORMAT_D32_SFLOAT_S8_UINT,
        // VK_FORMAT_D24_UNORM_S8_UINT,
        vk::format::d32_sfloat,
        vk::format::d32_sfloat_s8_uint,
        vk::format::d24_unorm_s8_uint
    };

    // We provide a selection of format support that we want to check is
    // supported on current hardware device.
    VkFormat depth_format =
      vk::select_depth_format(physical_device, format_support);

    vk::queue_indices queue_indices = physical_device.family_indices();
    std::println("Graphics Queue Family Index = {}", queue_indices.graphics);
    std::println("Compute Queue Family Index = {}", queue_indices.compute);
    std::println("Transfer Queue Family Index = {}", queue_indices.transfer);

    // setting up logical device
    std::array<float, 1> priorities = { 0.f };
    std::array<const char*, 1> extensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    vk::device_params logical_device_params = {
        .queue_priorities = priorities,
        .extensions = extensions,
        .queue_family_index = 0,
    };

    vk::device logical_device(physical_device, logical_device_params);

    vk::surface window_surface(api_instance, window);
    std::println("Starting implementation of the swapchain!!!");

    vk::surface_params surface_properties =
      vk::enumerate_surface(physical_device, window_surface);

    if (surface_properties.format.format != VK_FORMAT_UNDEFINED) {
        std::println("Surface Format.format is not undefined!!!");
    }

    vk::swapchain_params enumerate_swapchain_settings = {
        .width = (uint32_t)width,
        .height = (uint32_t)height,
        .present_index =
          physical_device.family_indices()
            .graphics, // presentation index just uses the graphics index
    };
    vk::swapchain main_swapchain(logical_device,
                                 window_surface,
                                 enumerate_swapchain_settings,
                                 surface_properties);

    // querying swapchain images
    // TODO: Make the images and framebuffers contained within the vk::swapchain
    // Considering if you have two display they will prob have their own set of
    // images to display to the two separate screens
    uint32_t image_count = 0;
    vkGetSwapchainImagesKHR(logical_device,
                            main_swapchain,
                            &image_count,
                            nullptr); // used to get the amount of images
    std::vector<VkImage> images(image_count);
    vkGetSwapchainImagesKHR(logical_device,
                            main_swapchain,
                            &image_count,
                            images.data()); // used to store in the images

    // Creating Images
    std::vector<vk::sample_image> swapchain_images(image_count);
    std::vector<vk::sample_image> swapchain_depth_images(image_count);

    VkExtent2D swapchain_extent = surface_properties.capabilities.currentExtent;

    // Setting up the images
    uint32_t layer_count = 1;
    uint32_t mip_levels = 1;
    for (uint32_t i = 0; i < swapchain_images.size(); i++) {
        vk::image_params swapchain_image_config = {
            .extent = { .width=swapchain_extent.width, .height=swapchain_extent.width },
            .format = surface_properties.format.format,
            .aspect = vk::image_aspect_flags::color_bit,
            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            .mip_levels = 1,
            .layer_count = 1,
            .phsyical_memory_properties = physical_device.memory_properties(),
        };

        swapchain_images[i] =
          vk::sample_image(logical_device, images[i], swapchain_image_config);

        // Creating Images for depth buffering
        vk::image_params image_config = {
            .extent = { .width=swapchain_extent.width, .height=swapchain_extent.width },
            .format = depth_format,
            .aspect = vk::image_aspect_flags::depth_bit,
            .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
            .mip_levels = 1,
            .layer_count = 1,
            .phsyical_memory_properties = physical_device.memory_properties(),
        };
        swapchain_depth_images[i] =
          vk::sample_image(logical_device, image_config);
    }

    // setting up command buffers
    std::vector<vk::command_buffer> swapchain_command_buffers(image_count);
    for (size_t i = 0; i < swapchain_command_buffers.size(); i++) {
        vk::command_params settings = {
            .levels = vk::command_levels::primary,
            .queue_index = enumerate_swapchain_settings.present_index,
            .flags = vk::command_pool_flags::reset,
        };

        swapchain_command_buffers[i] =
          vk::command_buffer(logical_device, settings);
    }

    // setting up renderpass

    // setting up attachments for the renderpass
    std::array<vk::attachment, 2> renderpass_attachments = {
        vk::attachment{
          .format = surface_properties.format.format,
          .layout = vk::image_layout::color_optimal,
          .samples = vk::sample_bit::count_1,
          .load = vk::attachment_load::clear,
          .store = vk::attachment_store::store,
          .stencil_load = vk::attachment_load::dont_care,
          .stencil_store = vk::attachment_store::dont_care,
          .initial_layout = vk::image_layout::undefined,
          .final_layout = vk::image_layout::present_src_khr,
        },
        vk::attachment{
          .format = depth_format,
          .layout = vk::image_layout::depth_stencil_optimal,
          .samples = vk::sample_bit::count_1,
          .load = vk::attachment_load::clear,
          .store = vk::attachment_store::dont_care,
          .stencil_load = vk::attachment_load::dont_care,
          .stencil_store = vk::attachment_store::dont_care,
          .initial_layout = vk::image_layout::undefined,
          .final_layout = vk::image_layout::depth_stencil_read_only_optimal,
        },
    };

    vk::renderpass main_renderpass(logical_device, renderpass_attachments);

    std::println("renderpass created!!!");

    // Setting up swapchain framebuffers

    std::vector<vk::framebuffer> swapchain_framebuffers(image_count);
    for (uint32_t i = 0; i < swapchain_framebuffers.size(); i++) {
        // image_view_attachments.push_back(swapchain_images[i].view);
        // image_view_attachments.push_back(swapchain_depth_images[i].view);

        // NOTE: This must match the amount of attachments the renderpass also
        // has to match the image_view attachment for per-framebuffers as well
        // I just set the size to whatever the renderpass attachment size are to
        // ensure this is the case Since you have an image for color attachment
        // and another image for the depth atttachment to specify
        std::array<VkImageView, renderpass_attachments.size()>
          image_view_attachments = { swapchain_images[i].image_view(),
                                     swapchain_depth_images[i].image_view() };

        vk::framebuffer_params framebuffer_info = {
            .renderpass = main_renderpass,
            .views = image_view_attachments,
            .extent = swapchain_extent
        };
        swapchain_framebuffers[i] =
          vk::framebuffer(logical_device, framebuffer_info);
    }

    std::println("Created VkFramebuffer's with size = {}",
                 swapchain_framebuffers.size());

    // setting up presentation queue to display commands to the screen
    vk::queue_params enumerate_present_queue{
        .family = 0,
        .index = 0,
    };
    vk::device_present_queue presentation_queue(
      logical_device, main_swapchain, enumerate_present_queue);

    // gets set with the renderpass
    std::array<float, 4> color = { 0.f, 0.5f, 0.5f, 1.f };

    std::println("Start implementing graphics pipeline!!!");

    // Now creating a vulkan graphics pipeline for the shader loading
    std::array<vk::shader_source, 2> shader_sources = {
        vk::shader_source{ .filename = "shader_samples/sample5/test.vert.spv",
                           .stage = vk::shader_stage::vertex },
        vk::shader_source{ .filename = "shader_samples/sample5/test.frag.spv",
                           .stage = vk::shader_stage::fragment },
    };

    // Setting up vertex attributes in the test shaders
    std::array<vk::vertex_attribute_entry, 4> attribute_entries = {
        vk::vertex_attribute_entry{
          .location = 0,
          .format = vk::format::rgb32_sfloat,
          .stride = offsetof(vk::vertex_input, position),
        },
        vk::vertex_attribute_entry{
          .location = 1,
          .format = vk::format::rgb32_sfloat,
          .stride = offsetof(vk::vertex_input, color),
        },
        vk::vertex_attribute_entry{
          .location = 2,
          .format = vk::format::rg32_sfloat,
          .stride = offsetof(vk::vertex_input, uv),
        },
        vk::vertex_attribute_entry{
          .location = 3,
          .format = vk::format::rgb32_sfloat,
          .stride = offsetof(vk::vertex_input, normals),
        }
    };

    std::array<vk::vertex_attribute, 1> attributes = {
        vk::vertex_attribute{
          // layout (set = 0, binding = 0)
          .binding = 0,
          .entries = attribute_entries,
          .stride = sizeof(vk::vertex_input),
          .input_rate = vk::input_rate::vertex,
        },
    };

    // To render triangle, we do not need to set any vertex attributes
    vk::shader_resource_info shader_info = {
        .sources = shader_sources,
        .vertex_attributes =
          attributes // this is to explicitly set to none, but also dont need to
                     // set this at all regardless
    };
    vk::shader_resource geometry_resource(logical_device, shader_info);
    geometry_resource.vertex_attributes(attributes);

    if (geometry_resource.is_valid()) {
        std::println("geometry resource is valid!");
    }

    // Setting up descriptor sets for graphics pipeline
    std::vector<vk::descriptor_entry> entries = {
    vk::descriptor_entry{
            // specifies "layout (set = 0, binding = 0) uniform GlobalUbo"
            .type = vk::buffer::uniform,
            .binding_point = {
                .binding = 0,
                .stage = vk::shader_stage::vertex,
            },
            .descriptor_count = 1,
        },
        vk::descriptor_entry{
            // layout (set = 0, binding = 1) uniform sampler2D
            .type = vk::buffer::combined_image_sampler,
            .binding_point = {
                .binding = 1,
                .stage = vk::shader_stage::fragment,
            },
            .descriptor_count = 1,
        }
    };
    vk::descriptor_layout set0_layout = {
        .slot = 0,               // indicate that this is descriptor set 0
                                 // set layout able to be allocated
        .max_sets = image_count, // max of descriptor sets able to allocate
                                 // this descriptor sets
        .entries = entries,      // specifies pool sizes and descriptor layout
    };
    vk::descriptor_resource set0_resource(logical_device, set0_layout);

    std::array<VkDescriptorSetLayout, 1> layouts = { set0_resource.layout() };

    // NEW!!
    std::array<vk::color_blend_attachment_state, 1> color_blend_attachments = {
        vk::color_blend_attachment_state{},
    };

    // NEW!!
    std::array<vk::dynamic_state, 2> dynamic_states = { vk::dynamic_state::viewport, vk::dynamic_state::scissor };

    vk::pipeline_params pipeline_configuration = {
        .renderpass = main_renderpass,
        .shader_modules = geometry_resource.handles(),
        .vertex_attributes = geometry_resource.vertex_attributes(),
        .vertex_bind_attributes = geometry_resource.vertex_bind_attributes(),
        .descriptor_layouts = layouts,
        .color_blend = {                                     // NEW!!
            .attachments = color_blend_attachments,          // NEW!!
        },
        .depth_stencil_enabled = true,                      // NEW!!
        .dynamic_states = dynamic_states,                   // NEW!!
    };
    vk::pipeline main_graphics_pipeline(logical_device, pipeline_configuration);

    // Loading mesh
    obj_model test_model(std::filesystem::path("asset_samples/viking_room.obj"),
                         logical_device,
                         physical_device);

    // Setting up descriptor sets for handling uniforms
    vk::uniform_params test_ubo_info = { .phsyical_memory_properties =
                                           physical_device.memory_properties(),
                                         .size_bytes = sizeof(global_uniform) };
    vk::uniform_buffer test_ubo =
      vk::uniform_buffer(logical_device, test_ubo_info);
    std::println("uniform_buffer.alive() = {}", test_ubo.alive());

    std::array<vk::write_buffer, 1> uniforms0 = { vk::write_buffer{
      .buffer = test_ubo, .offset = 0, .range = test_ubo.size_bytes() } };
    std::array<vk::write_buffer_descriptor, 1> uniforms = {
        vk::write_buffer_descriptor{ .dst_binding = 0, .uniforms = uniforms0 }
    };

    // Loading a texture -- for testing
    vk::texture_info config_texture = {
        .phsyical_memory_properties = physical_device.memory_properties(),
        .filepath = std::filesystem::path("asset_samples/viking_room.png")
    };
    vk::texture texture1(logical_device, config_texture);

    std::array<vk::write_image, 1> samplers = {
        vk::write_image{
          .sampler = texture1.image().sampler(),
          .view = texture1.image().image_view(),
          .layout = vk::image_layout::shader_read_only_optimal,
        },
    };

    // Moving update call here because now we add textures to set0
    std::array<vk::write_image_descriptor, 1> sample_images = {
        vk::write_image_descriptor{
          .dst_binding = 1,
          .sample_images = samplers,
        }
    };
    set0_resource.update(uniforms, sample_images);




    // IMGUI SETUP

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();

    io.ConfigFlags |=
    ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
    // io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable
    // Gamepad Controls
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // Enable Docking
    io.ConfigFlags |=
    ImGuiConfigFlags_ViewportsEnable; // Enable Multi-Viewport / Platform
                                        // Windows

    // io.ConfigViewportsNoAutoMerge = true;
    // io.ConfigViewportsNoAutoMerge = true;
    // io.ConfigViewportsNoTaskBarIcon = true;

    // Setup Dear ImGui style
    // ImGui::StyleColorsDark();
    // ImGui::StyleColorsClassic();
    // im_gui_layout_color_modification();

    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    // m_viewport_command_buffers.resize(p_swapchain_ctx.image_size());

    // for (size_t i = 0; i < m_viewport_command_buffers.size(); i++) {
    //     ::vk::command_params settings = {
    //         .levels = ::vk::command_levels::primary,
    //         // .queue_index = enumerate_swapchain_settings.present_index,
    //         .queue_index = 0,
    //         .flags = ::vk::command_pool_flags::reset,
    //     };
    //     m_viewport_command_buffers[i] =
    //     ::vk::command_buffer(m_driver, settings);
    // }

    // ::vk::descriptor_res
    // m_imgui_descriptor = ::vk::descriptor_resource(m_driver, {});
    // 1: create descriptor pool for IMGUI
    //  the size of the pool is very oversize, but it's copied from imgui
    //  demo itself.
    std::array<VkDescriptorPoolSize, 11> pool_sizes = {
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_SAMPLER, 100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                            100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER,
                            100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER,
                            100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                            100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,
                            100 },
        VkDescriptorPoolSize{ VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 100 }
    };

    VkDescriptorPoolCreateInfo desc_pool_create_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .pNext = nullptr,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = static_cast<uint32_t>(1000 * pool_sizes.size()),
        // .poolSizeCount = (uint32_t)std::size(pool_sizes),
        .poolSizeCount = static_cast<uint32_t>(pool_sizes.size()),
        .pPoolSizes = pool_sizes.data()
    };

    VkDescriptorPool desc_pool;
    vk::vk_check(vkCreateDescriptorPool(logical_device, &desc_pool_create_info, nullptr, &desc_pool),"vkCreateDescriptorPool");

    VkQueue temp_graphics_queue;
    vkGetDeviceQueue(logical_device, physical_device.family_indices().graphics, physical_device.family_indices().graphics, &temp_graphics_queue);
    ImGui_ImplGlfw_InitForVulkan(window, true);
    ImGui_ImplVulkan_InitInfo init_info = {};
    init_info.Instance = api_instance;
    init_info.PhysicalDevice = physical_device;
    init_info.Device = logical_device;
    init_info.Queue = temp_graphics_queue;
    init_info.RenderPass = main_renderpass;
    init_info.PipelineCache = nullptr;
    init_info.DescriptorPool = desc_pool;
    init_info.MinImageCount = 2;
    init_info.ImageCount = image_count;
    init_info.UseDynamicRendering = false;
    init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    ImGui_ImplVulkan_Init(&init_info);


    vk::image_params config_image = {
        .extent = { .width = static_cast<uint32_t>(width), .height = static_cast<uint32_t>(height) },
        .format = VK_FORMAT_R8G8B8A8_UNORM,
        .property = vk::memory_property::device_local_bit,
        .aspect = vk::image_aspect_flags::color_bit,
        .usage = vk::image_usage::color_attachment_bit | vk::image_usage::transfer_dst_bit | vk::image_usage::sampled_bit,
        .phsyical_memory_properties = physical_device.memory_properties(),
        .address_mode_u = vk::sampler_address_mode::clamp_to_edge,
        .addrses_mode_v = vk::sampler_address_mode::clamp_to_edge,
        .addrses_mode_w = vk::sampler_address_mode::clamp_to_edge,
    };
    vk::sample_image viewport_image(logical_device, config_image);

    // transition image layout uses image memory barrier
    transition_image_layout(logical_device, viewport_image, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);


    vk::image_params config_depth_image = {
        .extent = { .width = static_cast<uint32_t>(width), .height = static_cast<uint32_t>(height) },
        .format = depth_format,
        .property = vk::memory_property::device_local_bit,
        .aspect = vk::image_aspect_flags::depth_bit,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        .phsyical_memory_properties = physical_device.memory_properties(),
    };

    vk::sample_image depth_viewport_image(logical_device, config_depth_image);

    std::array<VkImageView, 2> offscreen_image_view = { viewport_image.image_view(), depth_viewport_image.image_view() };
    vk::framebuffer_params configuring_offscreen_framebuffer = {
        .renderpass = main_renderpass,
        .views = offscreen_image_view, // the framebuffer attachments should match the images
        .extent = swapchain_extent
    };
    vk::framebuffer offscreen_framebuffer(logical_device, configuring_offscreen_framebuffer);


    ImTextureID viewport_id = (ImTextureID)ImGui_ImplVulkan_AddTexture(
        viewport_image.sampler(), 
        viewport_image.image_view(), 
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
    );

    dockspace viewport_dockspace;

    bool fullscreen_enabled=true;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        uint32_t current_frame = presentation_queue.acquire_next_image();
        vk::command_buffer current = swapchain_command_buffers[current_frame];

        current.begin(vk::command_usage::simulatneous_use_bit);

        // renderpass begin/end must be within a recording command buffer
        // vk::renderpass_begin_params begin_renderpass = {
        //     .current_command = current,
        //     .extent = swapchain_extent,
        //     .current_framebuffer = swapchain_framebuffers[current_frame],
        //     .color = color,
        //     .subpass = vk::subpass_contents::inline_bit
        // };
        vk::renderpass_begin_params begin_renderpass = {
            .current_command = current,
            .extent = swapchain_extent,
            .current_framebuffer = offscreen_framebuffer,
            .color = color,
            .subpass = vk::subpass_contents::inline_bit
        };
        main_renderpass.begin(begin_renderpass);

        // Binding a graphics pipeline -- before drawing stuff
        // Inside of this graphics pipeline bind, is where you want to do the
        // drawing stuff to
        main_graphics_pipeline.bind(current);

        // Must be binded before descriptor resource gets binded
        test_model.bind(current);

        static auto start_time = std::chrono::high_resolution_clock::now();

        auto current_time = std::chrono::high_resolution_clock::now();
        float time = std::chrono::duration<float, std::chrono::seconds::period>(
                       current_time - start_time)
                       .count();

        // We set the uniforms and then we offload that to the GPU
        global_uniform ubo = {
            .model = glm::rotate(glm::mat4(1.0f),
                                 time * glm::radians(90.0f),
                                 glm::vec3(0.0f, 0.0f, 1.0f)),
            .view = glm::lookAt(glm::vec3(2.0f, 2.0f, 2.0f),
                                glm::vec3(0.0f, 0.0f, 0.0f),
                                glm::vec3(0.0f, 0.0f, 1.0f)),
            .proj = glm::perspective(glm::radians(45.0f),
                                     (float)swapchain_extent.width /
                                       (float)swapchain_extent.height,
                                     0.1f,
                                     10.0f)
        };
        ubo.proj[1][1] *= -1;
        test_ubo.update(&ubo);

        // Before we can send stuff to the GPU, since we already updated the
        // descriptor set 0 beforehand, we must bind that descriptor resource
        // before making any of the draw calls Something to note: You cannot
        // update descriptor sets in the process of a current-recording command
        // buffers or else that becomes undefined behavior
        set0_resource.bind(current, main_graphics_pipeline.layout());

        // Drawing-call to render actual triangle to the screen
        // vkCmdDrawIndexed(current, static_cast<uint32_t>(indices.size()), 1,
        // 0, 0, 0);
        test_model.draw(current);


        // BEGIN IMGUI
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // DO UI LOGIC BETWEEN HERE!

        // dockspace setup begin here
        ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;
        ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
        fullscreen_enabled = false;

        if (fullscreen_enabled) {
            ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->Pos);
            ImGui::SetNextWindowSize(viewport->Size);
            ImGui::SetNextWindowViewport(viewport->ID);
            window_flags |= ImGuiWindowFlags_NoTitleBar |
                            ImGuiWindowFlags_NoCollapse |
                            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
            window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus |
                            ImGuiWindowFlags_NoNavFocus;
        }

        if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode) {
            window_flags |= ImGuiWindowFlags_NoBackground;
        }

        bool is_dockspace_open=false;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        // dockspace end
        ImGui::Begin("Dockspace Demo", &is_dockspace_open, window_flags);
        ImGui::PopStyleVar();

        // Dockspace
        ImGuiIO& io = ImGui::GetIO();
        if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
            ImGuiID dockspace_id = ImGui::GetID("MyDockspace");
            ImGui::DockSpace(dockspace_id, ImVec2(0.f, 0.f), dockspace_flags);
        }

        ImGui::Begin("Viewport");

        // Get the size of the ImGui window
        ImVec2 viewport_size = ImGui::GetContentRegionAvail();

        // Display the offscreen texture
        // Note: Vulkan's Y-axis is inverted compared to OpenGL; 
        // you may need to flip UVs (0,0 to 1,1 vs 0,1 to 1,0)
        ImGui::Image(viewport_id, {static_cast<float>(width), static_cast<float>(height)});

        ImGui::End();
        

        // dockspace end
        // dockspace setup end here
        ImGui::End();


        // END IMGUI
        ImGui::Render();

        ImDrawData* draw_data = ImGui::GetDrawData();
        ImGui_ImplVulkan_RenderDrawData(draw_data, current);

        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
        }


        main_renderpass.end(current);
        current.end();

        // Submitting and then presenting to the screen
        std::array<const VkCommandBuffer, 1> commands = { current };
        // presentation_queue.submit_async(current);
        presentation_queue.submit_async(commands);
        presentation_queue.present_frame(current_frame);
    }

    // TODO: Make the cleanup much saner. For now we are cleaning it up like
    // Potentially bring back submit_resource_free([this](){ .. free stuff ..
    // }); (???)
    // this to ensure they are cleaned up in the proper order
    logical_device.wait();

    ImGui_ImplVulkan_Shutdown();
    vkDestroyDescriptorPool(logical_device, desc_pool, nullptr);
    viewport_image.destroy();

    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    // offscreen_framebuffer.destroy();
    if(offscreen_framebuffer != nullptr) {
        vkDestroyFramebuffer(logical_device, offscreen_framebuffer, nullptr);
    }
    // vkDestroyFramebuffer(logical_device, offscreen_framebuffer, nullptr);

    main_swapchain.destroy();

    texture1.destroy();
    set0_resource.destroy();
    test_ubo.destroy();
    test_model.destroy();

    for (auto& command : swapchain_command_buffers) {
        command.destroy();
    }

    for (auto& fb : swapchain_framebuffers) {
        fb.destroy();
    }

    for (auto& image : swapchain_images) {
        image.destroy();
    }

    for (auto& depth_img : swapchain_depth_images) {
        depth_img.destroy();
    }

    main_graphics_pipeline.destroy();
    geometry_resource.destroy();
    main_renderpass.destroy();
    presentation_queue.destroy();

    logical_device.destroy();
    window_surface.destroy();
    glfwDestroyWindow(window);
    api_instance.destroy();


    std::println("After Modifications Impliciations!!!");
    return 0;
}