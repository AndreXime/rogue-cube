#pragma once

#include <vulkan/vulkan.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

#define VK_CHECK(call)                                                   \
    do {                                                                 \
        VkResult result_ = (call);                                       \
        if (result_ != VK_SUCCESS) {                                     \
            fprintf(stderr, "%s falhou (%d)\n", #call, (int)result_);    \
            exit(1);                                                     \
        }                                                                \
    } while (0)

inline VkPhysicalDevice physicalDevice;
inline VkDevice device;

struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void* mapped = nullptr;
    uint32_t vertexCount = 0;
};

struct GpuTexture {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
};

inline uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memoryProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
    for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; i++)
        if ((typeBits & (1u << i)) && (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties)
            return i;
    fprintf(stderr, "Nenhum tipo de memória compatível\n");
    exit(1);
}

inline VkDeviceMemory allocateMemory(VkMemoryRequirements requirements, VkMemoryPropertyFlags properties) {
    VkMemoryAllocateInfo allocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocInfo.allocationSize = requirements.size;
    allocInfo.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties);
    VkDeviceMemory memory;
    VK_CHECK(vkAllocateMemory(device, &allocInfo, nullptr, &memory));
    return memory;
}

// Sempre host-visible e mapeado: em GPU integrada a memória é a mesma, e evita staging para vértices.
inline GpuBuffer createMappedBuffer(VkDeviceSize size, VkBufferUsageFlags usage) {
    GpuBuffer gpu;
    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    VK_CHECK(vkCreateBuffer(device, &bufferInfo, nullptr, &gpu.buffer));
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(device, gpu.buffer, &requirements);
    gpu.memory = allocateMemory(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK_CHECK(vkBindBufferMemory(device, gpu.buffer, gpu.memory, 0));
    VK_CHECK(vkMapMemory(device, gpu.memory, 0, size, 0, &gpu.mapped));
    return gpu;
}

template <typename Vertex>
GpuBuffer uploadVertices(const std::vector<Vertex>& vertices) {
    GpuBuffer gpu = createMappedBuffer(sizeof(Vertex) * vertices.size(), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    memcpy(gpu.mapped, vertices.data(), sizeof(Vertex) * vertices.size());
    gpu.vertexCount = (uint32_t)vertices.size();
    return gpu;
}

inline void destroyBuffer(GpuBuffer& gpu) {
    vkDestroyBuffer(device, gpu.buffer, nullptr);
    vkFreeMemory(device, gpu.memory, nullptr);
    gpu = {};
}

inline VkShaderModule loadShader(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        fprintf(stderr, "Não foi possível abrir %s (rode via make run)\n", path);
        exit(1);
    }
    std::vector<char> code((size_t)file.tellg());
    file.seekg(0);
    file.read(code.data(), (std::streamsize)code.size());

    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size();
    info.pCode = reinterpret_cast<const uint32_t*>(code.data());
    VkShaderModule module;
    VK_CHECK(vkCreateShaderModule(device, &info, nullptr, &module));
    return module;
}

inline VkImageView createImageView(VkImage image, VkImageViewType type, VkFormat format,
                                   VkImageAspectFlags aspect, uint32_t layers = 1) {
    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = image;
    viewInfo.viewType = type;
    viewInfo.format = format;
    viewInfo.subresourceRange = {aspect, 0, 1, 0, layers};
    VkImageView view;
    VK_CHECK(vkCreateImageView(device, &viewInfo, nullptr, &view));
    return view;
}

inline VkImage createImage(uint32_t width, uint32_t height, uint32_t layers, VkFormat format, VkImageUsageFlags usage) {
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = format;
    imageInfo.extent = {width, height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = layers;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = usage;
    VkImage image;
    VK_CHECK(vkCreateImage(device, &imageInfo, nullptr, &image));
    return image;
}

inline void transitionLayout(VkCommandBuffer cmd, VkImage image, uint32_t layers,
                             VkImageLayout from, VkImageLayout to,
                             VkAccessFlags srcAccess, VkAccessFlags dstAccess,
                             VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage) {
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.srcAccessMask = srcAccess;
    barrier.dstAccessMask = dstAccess;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, layers};
    vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

inline GpuTexture uploadTextureArray(VkQueue queue, VkCommandPool commandPool,
                                     const std::vector<uint8_t>& pixels, uint32_t size, uint32_t layers) {
    GpuBuffer staging = createMappedBuffer(pixels.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    memcpy(staging.mapped, pixels.data(), pixels.size());

    GpuTexture texture;
    const VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    texture.image = createImage(size, size, layers, format, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(device, texture.image, &requirements);
    texture.memory = allocateMemory(requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkBindImageMemory(device, texture.image, texture.memory, 0));

    VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VK_CHECK(vkAllocateCommandBuffers(device, &allocInfo, &cmd));
    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_CHECK(vkBeginCommandBuffer(cmd, &beginInfo));

    transitionLayout(cmd, texture.image, layers, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     0, VK_ACCESS_TRANSFER_WRITE_BIT,
                     VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, layers};
    region.imageExtent = {size, size, 1};
    vkCmdCopyBufferToImage(cmd, staging.buffer, texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    transitionLayout(cmd, texture.image, layers, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                     VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

    VK_CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;
    VK_CHECK(vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE));
    VK_CHECK(vkQueueWaitIdle(queue));
    vkFreeCommandBuffers(device, commandPool, 1, &cmd);
    destroyBuffer(staging);

    texture.view = createImageView(texture.image, VK_IMAGE_VIEW_TYPE_2D_ARRAY, format, VK_IMAGE_ASPECT_COLOR_BIT, layers);
    return texture;
}
