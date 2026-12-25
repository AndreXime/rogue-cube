#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#define VK_USE_PLATFORM_XLIB_KHR
#include <vulkan/vulkan.h>

#include "audio.hpp"
#include "feedback.hpp"
#include "gpu.hpp"
#include "models.hpp"
#include "pause.hpp"
#include "shop.hpp"
#include "waves.hpp"
#include "weapons.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

constexpr int FRAMES_IN_FLIGHT = 2;
constexpr float REACH = 6.0f;
constexpr float RENDER_DISTANCE = 130.0f;
constexpr int OVERLAY_CAPACITY = 8192;
constexpr int ENTITY_CAPACITY = 16384;

void pushScreenQuad(std::vector<Vertex>& out, float x0, float y0, float x1, float y1,
                    float depth, float layer, float shade) {
    Vertex corners[4] = {
        {{x0, y0, depth}, {0, 0}, layer, shade},
        {{x1, y0, depth}, {1, 0}, layer, shade},
        {{x1, y1, depth}, {1, 1}, layer, shade},
        {{x0, y1, depth}, {0, 1}, layer, shade},
    };
    for (int i : {0, 1, 2, 0, 2, 3}) out.push_back(corners[i]);
}

float textGlyphWidth(float height, float aspect) { return height / aspect * 0.72f; }

float measureText(const char* text, float height, float aspect) {
    int n = 0;
    for (const char* p = text; *p; p++) n++;
    if (n == 0) return 0;
    float w = textGlyphWidth(height, aspect);
    return (n - 1) * w * 1.32f + w;
}

void pushText(std::vector<Vertex>& out, const char* text, float x, float y, float height, float aspect, float shade) {
    float w = textGlyphWidth(height, aspect);
    for (const char* p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 'a' + 'A');
        if (ch < FONT_FIRST || ch >= FONT_FIRST + FONT_GLYPHS) ch = '?';
        if (*p != ' ') {
            float layer = (float)(TEX_FONT + (ch - FONT_FIRST));
            pushScreenQuad(out, x, y, x + w, y + height, 0, layer, shade);
        }
        x += w * 1.32f;
    }
}

// Coordenadas em NDC. Todo o HUD fica com profundidade perto de 0 e passa no teste LESS na frente do mundo,
// e o que deve aparecer por cima recebe profundidade menor.
float hudIconShade(uint8_t item) {
    switch (item) {
        case ITEM_SHOTGUN: return 1.25f;
        case ITEM_CROSSBOW: return 0.75f;
        case ITEM_SPEAR: return 1.2f;
        case ITEM_HAMMER: return 0.7f;
        case ITEM_BOMB: return 1.4f;
        default: return 1.0f;
    }
}

float hudIconLayer(uint8_t item) {
    if (item == ITEM_SWORD || item == ITEM_SPEAR || item == ITEM_HAMMER) return (float)TEX_SWORD_ICON;
    return (float)TEX_GUN_ICON;
}

void pushHud(std::vector<Vertex>& out, float aspect, const Player& player, const uint8_t* bar, int barSize,
             int selectedSlot, int wave) {
    const float crossLength = 0.025f, crossThickness = 0.003f;
    pushScreenQuad(out, -crossLength / aspect, -crossThickness, crossLength / aspect, crossThickness, 0, -1, 1);
    pushScreenQuad(out, -crossThickness / aspect, -crossLength, crossThickness / aspect, crossLength, 0, -1, 1);
    if (player.hammerCharging) {
        float w = 0.12f * (player.hammerCharge / 1.35f);
        pushScreenQuad(out, -w / aspect, 0.04f, w / aspect, 0.05f, 0, -1, 1.2f);
    }

    const float slotHeight = 0.12f, gapHeight = 0.015f, top = 0.82f;
    const float slotWidth = slotHeight / aspect, gapWidth = gapHeight / aspect;
    float left = -(barSize * slotWidth + (barSize - 1) * gapWidth) / 2;
    pushScreenQuad(out, left - gapWidth, top - gapHeight, -left + gapWidth, top + slotHeight + gapHeight, 0.002f, -1, 0.15f);
    for (int i = 0; i < barSize; i++) {
        float x0 = left + i * (slotWidth + gapWidth);
        if (i == selectedSlot)
            pushScreenQuad(out, x0 - gapWidth * 0.6f, top - gapHeight * 0.6f,
                           x0 + slotWidth + gapWidth * 0.6f, top + slotHeight + gapHeight * 0.6f, 0.001f, -1, 1);
        pushScreenQuad(out, x0, top, x0 + slotWidth, top + slotHeight, 0, hudIconLayer(bar[i]), hudIconShade(bar[i]));
    }

    const float heart = 0.055f, heartGap = 0.008f;
    float heartWidth = heart / aspect;
    float heartsLeft = -0.95f;
    float heartsTop = 0.68f;
    int heartCount = std::max(10, (player.combat.maxHealth + 1) / 2);
    for (int i = 0; i < heartCount; i++) {
        int row = i / 10;
        int col = i % 10;
        float hx = heartsLeft + col * (heartWidth + heartGap / aspect);
        float hy = heartsTop - row * (heart + 0.01f);
        float layer = player.combat.health > i * 2 ? TEX_HEART : TEX_HEART_EMPTY;
        pushScreenQuad(out, hx, hy, hx + heartWidth, hy + heart, 0, layer, 1);
    }
    char waveText[24];
    snprintf(waveText, sizeof waveText, "ONDA %d", wave);
    pushText(out, waveText, -0.95f, -0.92f, 0.085f, aspect, 1.2f);
    char coinText[24];
    snprintf(coinText, sizeof coinText, "%d MOEDAS", player.coins);
    pushText(out, coinText, -0.95f, -0.80f, 0.06f, aspect, 1.15f);
    pushText(out, dayPhaseName(wave), -0.95f, -0.72f, 0.038f, aspect, 1.1f);
    if (wave > 0 && wave % 5 == 0) pushText(out, "CHEFE", -0.95f, -0.64f, 0.034f, aspect, 1.2f);
    uint8_t item = barSize > 0 ? bar[selectedSlot] : ITEM_GUN;
    char ammoText[32] = "";
    if (item == ITEM_GUN) {
        if (player.reloadIn > 0 && player.reloadKind == ITEM_GUN) snprintf(ammoText, sizeof ammoText, "RECARREGA");
        else snprintf(ammoText, sizeof ammoText, "%d/%d", player.ammo, playerMagSize(player));
    } else if (item == ITEM_SHOTGUN) {
        if (player.reloadIn > 0 && player.reloadKind == ITEM_SHOTGUN) snprintf(ammoText, sizeof ammoText, "RECARREGA");
        else snprintf(ammoText, sizeof ammoText, "%d/%d", player.shotgunAmmo, SHOTGUN_MAG);
    } else if (item == ITEM_CROSSBOW) {
        if (player.reloadIn > 0 && player.reloadKind == ITEM_CROSSBOW) snprintf(ammoText, sizeof ammoText, "RECARREGA");
        else snprintf(ammoText, sizeof ammoText, "%d/1", player.crossbowLoaded ? 1 : 0);
    } else if (item == ITEM_BOMB) {
        snprintf(ammoText, sizeof ammoText, "%d/%d", player.bombs, BOMB_STOCK_MAX);
    }
    if (ammoText[0]) pushText(out, ammoText, 0.52f, 0.70f, 0.05f, aspect, 1.15f);
}

void pushShop(std::vector<Vertex>& out, float aspect, const Player& player, int wave, int hoverRow) {
    pushScreenQuad(out, -1, -1, 1, 1, 0.003f, -1, 0.18f);
    pushScreenQuad(out, -0.72f, -0.72f, 0.72f, 0.72f, 0.002f, -1, 0.08f);
    char title[40];
    snprintf(title, sizeof title, "LOJA  ONDA %d", wave);
    pushText(out, title, -0.62f, -0.68f, 0.055f, aspect, 1.2f);
    pushText(out, dayPhaseName(wave), -0.62f, -0.62f, 0.035f, aspect, 1.05f);
    char wallet[24];
    snprintf(wallet, sizeof wallet, "MOEDAS %d", player.coins);
    pushText(out, wallet, -0.62f, -0.58f, 0.038f, aspect, 1.1f);
    int rows = shopRowCount(player);
    for (int row = 0; row < rows - 1; row++) {
        int i = shopOfferAtRow(player, row);
        float y0 = shopRowTop(row);
        float y1 = shopRowBottom(row);
        bool hover = row == hoverRow;
        bool can = shopCanBuy(player, i);
        pushScreenQuad(out, -0.64f, y0, 0.64f, y1, 0.001f, -1, hover ? 0.35f : 0.14f);
        char left[48];
        char right[24];
        bool nameless = i == SHOP_HEAL || i == SHOP_KNOCK || i == SHOP_JUMP || i == SHOP_MAG || i == SHOP_SELL_HP ||
                        i == SHOP_SHOTGUN || i == SHOP_SPEAR || i == SHOP_BOMB || i == SHOP_HAMMER || i == SHOP_CROSSBOW;
        if (nameless) snprintf(left, sizeof left, "%s", shopOfferName(i));
        else snprintf(left, sizeof left, "%s %d", shopOfferName(i), shopOfferLevel(player, i) + 1);
        if (i == SHOP_SELL_HP) snprintf(right, sizeof right, "+6 MOEDAS");
        else snprintf(right, sizeof right, "%d MOEDAS", shopPrice(player, i));
        float rowY = y0 + 0.008f;
        float rowH = 0.028f;
        float shade = can ? 1.15f : 0.45f;
        pushText(out, left, -0.60f, rowY, rowH, aspect, shade);
        pushText(out, right, 0.60f - measureText(right, rowH, aspect), rowY, rowH, aspect, shade);
    }
    float y0 = shopRowTop(rows - 1);
    float y1 = shopRowBottom(rows - 1);
    pushScreenQuad(out, -0.64f, y0, 0.64f, y1, 0.001f, -1, hoverRow == rows - 1 ? 0.4f : 0.2f);
    pushText(out, "CONTINUAR", -0.28f, y0 + 0.008f, 0.032f, aspect, 1.2f);
    pushText(out, "W/S  ENTER", -0.28f, 0.62f, 0.04f, aspect, 0.7f);
}

void pushPause(std::vector<Vertex>& out, float aspect, int cursor) {
    pushScreenQuad(out, -1, -1, 1, 1, 0.003f, -1, 0.10f);
    pushScreenQuad(out, -0.50f, -0.42f, 0.50f, 0.48f, 0.002f, -1, 0.07f);
    const char* title = "PAUSADO";
    float titleH = 0.085f;
    pushText(out, title, -measureText(title, titleH, aspect) * 0.5f, -0.34f, titleH, aspect, 1.25f);
    const char* labels[2] = {"CONTINUAR", "SAIR DO JOGO"};
    for (int i = 0; i < 2; i++) {
        float y0 = pauseBtnTop(i);
        float y1 = pauseBtnBottom(i);
        bool hover = i == cursor;
        pushScreenQuad(out, pauseBtnLeft(), y0, pauseBtnRight(), y1, 0.001f, -1, hover ? 0.42f : 0.16f);
        float h = 0.048f;
        float tw = measureText(labels[i], h, aspect);
        pushText(out, labels[i], -tw * 0.5f, y0 + 0.052f, h, aspect, hover ? 1.2f : 0.85f);
    }
    pushText(out, "ESC  ENTER", -measureText("ESC  ENTER", 0.032f, aspect) * 0.5f, 0.40f, 0.032f, aspect, 0.65f);
}

// Levemente maior que o bloco para as linhas não brigarem com as faces no depth buffer.
void pushBlockOutline(std::vector<Vertex>& out, const int block[3]) {
    const float margin = 0.002f, size = 1 + 2 * margin;
    auto corner = [&](int i) -> Vertex {
        return {{block[0] - margin + (i & 1) * size, block[1] - margin + ((i >> 1) & 1) * size,
                 block[2] - margin + ((i >> 2) & 1) * size}, {0, 0}, -1, 0};
    };
    for (int i = 0; i < 8; i++)
        for (int axisBit : {1, 2, 4})
            if (!(i & axisBit)) {
                out.push_back(corner(i));
                out.push_back(corner(i | axisBit));
            }
}

Vec3 findSpawnPoint() { return villageCenter(); }

int main() {
    // ---------- Janela X11 ----------
    Display* display = XOpenDisplay(nullptr);
    if (!display) {
        fprintf(stderr, "Não foi possível conectar ao servidor X (XWayland)\n");
        return 1;
    }
    int screen = DefaultScreen(display);
    uint32_t windowWidth = (uint32_t)DisplayWidth(display, screen);
    uint32_t windowHeight = (uint32_t)DisplayHeight(display, screen);
    Window window = XCreateSimpleWindow(display, DefaultRootWindow(display), 0, 0,
                                        windowWidth, windowHeight, 0, 0, 0);
    XStoreName(display, window, "mine");
    XSelectInput(display, window, KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
                 PointerMotionMask | StructureNotifyMask | FocusChangeMask);

    XSizeHints sizeHints{};
    sizeHints.flags = PMinSize;
    sizeHints.min_width = 640;
    sizeHints.min_height = 360;
    XSetWMNormalHints(display, window, &sizeHints);

    Atom wmDeleteWindow = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &wmDeleteWindow, 1);
    XkbSetDetectableAutoRepeat(display, True, nullptr);

    char emptyBitmap[1] = {0};
    Pixmap blankPixmap = XCreateBitmapFromData(display, window, emptyBitmap, 1, 1);
    XColor black{};
    Cursor invisibleCursor = XCreatePixmapCursor(display, blankPixmap, blankPixmap, &black, &black, 0, 0);

    Atom netWmState = XInternAtom(display, "_NET_WM_STATE", False);
    Atom fullscreen = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
    XChangeProperty(display, window, netWmState, XA_ATOM, 32, PropModeReplace,
                    (unsigned char*)&fullscreen, 1);

    XMapWindow(display, window);

    XEvent full{};
    full.xclient.type = ClientMessage;
    full.xclient.window = window;
    full.xclient.message_type = netWmState;
    full.xclient.format = 32;
    full.xclient.data.l[0] = 1;
    full.xclient.data.l[1] = (long)fullscreen;
    full.xclient.data.l[3] = 1;
    XSendEvent(display, DefaultRootWindow(display), False,
               SubstructureNotifyMask | SubstructureRedirectMask, &full);
    XFlush(display);

    bool mapped = false;
    for (int i = 0; i < 64 && !mapped; i++) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == MapNotify) mapped = true;
        if (event.type == ConfigureNotify) {
            windowWidth = (uint32_t)event.xconfigure.width;
            windowHeight = (uint32_t)event.xconfigure.height;
        }
    }
    XWindowAttributes attrs{};
    XGetWindowAttributes(display, window, &attrs);
    if (attrs.width > 0) windowWidth = (uint32_t)attrs.width;
    if (attrs.height > 0) windowHeight = (uint32_t)attrs.height;

    // ---------- Instância, superfície e dispositivo ----------
    const char* instanceExtensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_XLIB_SURFACE_EXTENSION_NAME};
    VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    appInfo.pApplicationName = "mine";
    appInfo.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo instanceInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = 2;
    instanceInfo.ppEnabledExtensionNames = instanceExtensions;
    VkInstance instance;
    VK_CHECK(vkCreateInstance(&instanceInfo, nullptr, &instance));

    VkXlibSurfaceCreateInfoKHR surfaceInfo{VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR};
    surfaceInfo.dpy = display;
    surfaceInfo.window = window;
    VkSurfaceKHR surface;
    VK_CHECK(vkCreateXlibSurfaceKHR(instance, &surfaceInfo, nullptr, &surface));

    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    uint32_t queueFamily = UINT32_MAX;
    bool pickedRealGpu = false;
    for (VkPhysicalDevice candidate : devices) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(candidate, &properties);
        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
        for (uint32_t i = 0; i < familyCount; i++) {
            VkBool32 canPresent = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &canPresent);
            if (!(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !canPresent) continue;
            // Prefere GPU real ao llvmpipe (renderizador em CPU).
            bool realGpu = properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU;
            if (queueFamily == UINT32_MAX || (realGpu && !pickedRealGpu)) {
                physicalDevice = candidate;
                queueFamily = i;
                pickedRealGpu = realGpu;
            }
            break;
        }
    }
    if (queueFamily == UINT32_MAX) {
        fprintf(stderr, "Nenhuma GPU com suporte a gráficos e apresentação\n");
        return 1;
    }
    VkPhysicalDeviceProperties gpuProperties;
    vkGetPhysicalDeviceProperties(physicalDevice, &gpuProperties);
    printf("GPU: %s\n", gpuProperties.deviceName);

    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueInfo.queueFamilyIndex = queueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;
    const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = 1;
    deviceInfo.ppEnabledExtensionNames = deviceExtensions;
    VK_CHECK(vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device));
    VkQueue queue;
    vkGetDeviceQueue(device, queueFamily, 0, &queue);

    // ---------- Swapchain ----------
    VkSurfaceCapabilitiesKHR capabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);
    VkExtent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX || extent.width == 0 || extent.height == 0)
        extent = {windowWidth, windowHeight};

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());
    // UNORM para as cores aparecerem exatamente como geradas, sem correção sRGB.
    VkSurfaceFormatKHR surfaceFormat = formats[0];
    for (const VkSurfaceFormatKHR& format : formats)
        if (format.format == VK_FORMAT_B8G8R8A8_UNORM) surfaceFormat = format;

    uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0) imageCount = std::min(imageCount, capabilities.maxImageCount);

    VkSwapchainCreateInfoKHR swapchainInfo{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    swapchainInfo.surface = surface;
    swapchainInfo.minImageCount = imageCount;
    swapchainInfo.imageFormat = surfaceFormat.format;
    swapchainInfo.imageColorSpace = surfaceFormat.colorSpace;
    swapchainInfo.imageExtent = extent;
    swapchainInfo.imageArrayLayers = 1;
    swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainInfo.preTransform = capabilities.currentTransform;
    swapchainInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapchainInfo.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    swapchainInfo.clipped = VK_TRUE;
    VkSwapchainKHR swapchain;
    VK_CHECK(vkCreateSwapchainKHR(device, &swapchainInfo, nullptr, &swapchain));

    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
    std::vector<VkImage> swapchainImages(imageCount);
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, swapchainImages.data());
    std::vector<VkImageView> swapchainViews(imageCount);
    for (uint32_t i = 0; i < imageCount; i++)
        swapchainViews[i] = createImageView(swapchainImages[i], VK_IMAGE_VIEW_TYPE_2D, surfaceFormat.format, VK_IMAGE_ASPECT_COLOR_BIT);

    // ---------- Depth buffer ----------
    const VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;
    VkImage depthImage = createImage(extent.width, extent.height, 1, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
    VkMemoryRequirements depthRequirements;
    vkGetImageMemoryRequirements(device, depthImage, &depthRequirements);
    VkDeviceMemory depthMemory = allocateMemory(depthRequirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VK_CHECK(vkBindImageMemory(device, depthImage, depthMemory, 0));
    VkImageView depthView = createImageView(depthImage, VK_IMAGE_VIEW_TYPE_2D, depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT);

    // ---------- Render pass e framebuffers ----------
    VkAttachmentDescription attachments[2]{};
    attachments[0].format = surfaceFormat.format;
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    attachments[1] = attachments[0];
    attachments[1].format = depthFormat;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassInfo.attachmentCount = 2;
    renderPassInfo.pAttachments = attachments;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;
    VkRenderPass renderPass;
    VK_CHECK(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass));

    std::vector<VkFramebuffer> framebuffers(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        VkImageView views[] = {swapchainViews[i], depthView};
        VkFramebufferCreateInfo framebufferInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 2;
        framebufferInfo.pAttachments = views;
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;
        VK_CHECK(vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffers[i]));
    }

    // ---------- Comandos ----------
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamily;
    VkCommandPool commandPool;
    VK_CHECK(vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool));

    VkCommandBuffer commandBuffers[FRAMES_IN_FLIGHT];
    VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandInfo.commandPool = commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = FRAMES_IN_FLIGHT;
    VK_CHECK(vkAllocateCommandBuffers(device, &commandInfo, commandBuffers));

    // ---------- Texturas e descriptor set ----------
    GpuTexture blockTextures = uploadTextureArray(queue, commandPool, generateTextures(), TEXTURE_SIZE, TEXTURE_COUNT);

    VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = samplerInfo.addressModeV = samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    VkSampler sampler;
    VK_CHECK(vkCreateSampler(device, &samplerInfo, nullptr, &sampler));

    VkDescriptorSetLayoutBinding textureBinding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo setLayoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    setLayoutInfo.bindingCount = 1;
    setLayoutInfo.pBindings = &textureBinding;
    VkDescriptorSetLayout setLayout;
    VK_CHECK(vkCreateDescriptorSetLayout(device, &setLayoutInfo, nullptr, &setLayout));

    VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    VkDescriptorPoolCreateInfo descriptorPoolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    descriptorPoolInfo.maxSets = 1;
    descriptorPoolInfo.poolSizeCount = 1;
    descriptorPoolInfo.pPoolSizes = &poolSize;
    VkDescriptorPool descriptorPool;
    VK_CHECK(vkCreateDescriptorPool(device, &descriptorPoolInfo, nullptr, &descriptorPool));

    VkDescriptorSetAllocateInfo setAllocInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    setAllocInfo.descriptorPool = descriptorPool;
    setAllocInfo.descriptorSetCount = 1;
    setAllocInfo.pSetLayouts = &setLayout;
    VkDescriptorSet descriptorSet;
    VK_CHECK(vkAllocateDescriptorSets(device, &setAllocInfo, &descriptorSet));

    VkDescriptorImageInfo imageDescriptor{sampler, blockTextures.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet descriptorWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    descriptorWrite.dstSet = descriptorSet;
    descriptorWrite.dstBinding = 0;
    descriptorWrite.descriptorCount = 1;
    descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrite.pImageInfo = &imageDescriptor;
    vkUpdateDescriptorSets(device, 1, &descriptorWrite, 0, nullptr);

    // ---------- Pipelines ----------
    VkShaderModule vertexShader = loadShader("shaders/block.vert.spv");
    VkShaderModule fragmentShader = loadShader("shaders/block.frag.spv");
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vertexShader, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, "main", nullptr};

    VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription vertexAttributes[4] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
        {2, 0, VK_FORMAT_R32_SFLOAT, offsetof(Vertex, layer)},
        {3, 0, VK_FORMAT_R32_SFLOAT, offsetof(Vertex, shade)},
    };
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = 4;
    vertexInput.pVertexAttributeDescriptions = vertexAttributes;

    VkPipelineInputAssemblyStateCreateInfo triangleAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    triangleAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineInputAssemblyStateCreateInfo lineAssembly = triangleAssembly;
    lineAssembly.topology = VK_PRIMITIVE_TOPOLOGY_LINE_LIST;

    VkViewport viewport{0, 0, (float)extent.width, (float)extent.height, 0, 1};
    VkRect2D scissor{{0, 0}, extent};
    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    // Sem culling: folhas e vidro precisam aparecer dos dois lados, e faces ocultas já saem na geração da malha.
    VkPipelineRasterizationStateCreateInfo rasterizer{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthStencil{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = 1;
    colorBlend.pAttachments = &blendAttachment;

    VkPushConstantRange pushRange{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ScenePush)};
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &setLayout;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    VkPipelineLayout pipelineLayout;
    VK_CHECK(vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout));

    VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &triangleAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisample;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlend;
    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = renderPass;
    VkPipeline trianglePipeline, linePipeline, waterPipeline;
    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &trianglePipeline));
    pipelineInfo.pInputAssemblyState = &lineAssembly;
    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &linePipeline));

    // Água translúcida: mistura com o que já foi desenhado e não grava profundidade para não esconder o fundo.
    VkPipelineColorBlendAttachmentState waterBlend = blendAttachment;
    waterBlend.blendEnable = VK_TRUE;
    waterBlend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    waterBlend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    waterBlend.colorBlendOp = VK_BLEND_OP_ADD;
    waterBlend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    waterBlend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    waterBlend.alphaBlendOp = VK_BLEND_OP_ADD;
    VkPipelineColorBlendStateCreateInfo waterColorBlend = colorBlend;
    waterColorBlend.pAttachments = &waterBlend;
    VkPipelineDepthStencilStateCreateInfo waterDepth = depthStencil;
    waterDepth.depthWriteEnable = VK_FALSE;
    pipelineInfo.pInputAssemblyState = &triangleAssembly;
    pipelineInfo.pColorBlendState = &waterColorBlend;
    pipelineInfo.pDepthStencilState = &waterDepth;
    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &waterPipeline));

    // ---------- Sincronização ----------
    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VkSemaphore imageAvailable[FRAMES_IN_FLIGHT];
    VkFence frameFences[FRAMES_IN_FLIGHT];
    GpuBuffer overlayBuffers[FRAMES_IN_FLIGHT];
    GpuBuffer entityBuffers[FRAMES_IN_FLIGHT];
    for (int i = 0; i < FRAMES_IN_FLIGHT; i++) {
        VK_CHECK(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailable[i]));
        VK_CHECK(vkCreateFence(device, &fenceInfo, nullptr, &frameFences[i]));
        overlayBuffers[i] = createMappedBuffer(sizeof(Vertex) * OVERLAY_CAPACITY, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        entityBuffers[i] = createMappedBuffer(sizeof(Vertex) * ENTITY_CAPACITY, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    }
    // Um por imagem da swapchain: o present pode segurar o semáforo depois que o frame termina.
    std::vector<VkSemaphore> renderFinished(imageCount);
    for (VkSemaphore& semaphore : renderFinished)
        VK_CHECK(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore));

    // ---------- Mundo ----------
    auto worldStart = std::chrono::steady_clock::now();
    generateVillage();
    GpuBuffer opaqueMeshes[CHUNKS_X][CHUNKS_Z]{};
    GpuBuffer waterMeshes[CHUNKS_X][CHUNKS_Z]{};
    for (auto& column : chunkDirty)
        for (bool& dirty : column) dirty = true;
    auto replaceMesh = [](GpuBuffer& gpu, const std::vector<Vertex>& vertices) {
        if (gpu.buffer) destroyBuffer(gpu);
        if (!vertices.empty()) gpu = uploadVertices(vertices);
    };
    auto rebuildDirtyChunks = [&]() {
        bool waited = false;
        for (int cx = 0; cx < CHUNKS_X; cx++)
            for (int cz = 0; cz < CHUNKS_Z; cz++) {
                if (!chunkDirty[cx][cz]) continue;
                if (!waited) {
                    vkDeviceWaitIdle(device);
                    waited = true;
                }
                ChunkMesh mesh = buildChunkMesh(cx, cz);
                replaceMesh(opaqueMeshes[cx][cz], mesh.opaque);
                replaceMesh(waterMeshes[cx][cz], mesh.water);
                chunkDirty[cx][cz] = false;
            }
    };
    rebuildDirtyChunks();
    printf("Mundo %dx%dx%d gerado em %.0f ms\n", WORLD_X, WORLD_Y, WORLD_Z,
           std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - worldStart).count());

    // ---------- Estado do jogo ----------
    const float aspect = (float)extent.width / extent.height;
    const Mat4 projection = perspective(70.0f * (float)M_PI / 180.0f, aspect, 0.05f, 300.0f);
    const Mat4 screenSpace = identity();

    Player player;
    player.feet = findSpawnPoint();
    player.combat = makePlayerCombatant();
    CameraShake shake;
    Audio audio;
    initAudio(audio);
    std::vector<Zombie> zombies;
    std::vector<Bullet> bullets;
    std::vector<Gib> gibs;
    float campfireHealIn = 0;
    WaveState waves;
    float yaw = 0.0f, pitch = -0.2f;
    struct {
        bool forward, back, left, right, jump, descend, sprint, attack;
    } controls{};
    int selectedSlot = 0;
    int lastSlot = 0;
    bool wasAttack = false;
    RayHit target{};
    bool hasTarget = false;

    bool running = true, hasFocus = false, pointerGrabbed = false, paused = false;
    int pauseCursor = 0;
    int centerX = (int)windowWidth / 2, centerY = (int)windowHeight / 2;
    int lastPointerX = centerX, lastPointerY = centerY;
    uint32_t frame = 0;
    auto lastTime = std::chrono::steady_clock::now();
    float titleTimer = 0;
    int framesSinceTitle = 0;

    printf("Vila-arena: pistola no 1, espada no 2. Clique esquerdo dispara/ataca. "
           "WASD anda, espaco pula, R recarrega, Esc pausa. Na loja: W/S escolhe, Enter compra ou segue. "
           "Morrer reinicia a run.\n");

    while (running) {
        uint8_t hotbar[HOTBAR_CAP];
        int hotbarSize = fillHotbar(player, hotbar);
        if (hotbarSize < 1) hotbarSize = 1;
        if (selectedSlot >= hotbarSize) selectedSlot = 0;
        float mouseDeltaX = 0, mouseDeltaY = 0;
        while (XPending(display)) {
            XEvent event;
            XNextEvent(display, &event);
            switch (event.type) {
                case KeyPress:
                case KeyRelease: {
                    bool pressed = event.type == KeyPress;
                    KeySym key = XLookupKeysym(&event.xkey, 0);
                    if (key == XK_Escape && pressed) {
                        paused = !paused;
                        pauseCursor = 0;
                        if (paused) {
                            controls = {};
                            wasAttack = false;
                            player.hammerCharging = false;
                            player.hammerCharge = 0;
                        }
                    }
                    if (paused && pressed) {
                        if (key == XK_w || key == XK_Up) pauseCursor = pauseCursorWrap(pauseCursor, -1);
                        if (key == XK_s || key == XK_Down) pauseCursor = pauseCursorWrap(pauseCursor, 1);
                        if (key == XK_Return || key == XK_KP_Enter) {
                            if (pauseCursor == PAUSE_QUIT) running = false;
                            else paused = false;
                        }
                    }
                    if (paused) break;
                    if (waves.shopping && pressed) {
                        if (key == XK_w || key == XK_Up)
                            waves.shopCursor = shopCursorWrap(player, waves.shopCursor, -1);
                        if (key == XK_s || key == XK_Down)
                            waves.shopCursor = shopCursorWrap(player, waves.shopCursor, 1);
                        if (key == XK_Return || key == XK_KP_Enter) {
                            int offer = shopOfferAtRow(player, waves.shopCursor);
                            if (offer < 0) beginNextWave(waves, zombies);
                            else if (shopBuy(player, offer)) playSfx(audio, SFX_BUY);
                        }
                    }
                    if (waves.shopping) break;
                    switch (key) {
                        case XK_w: controls.forward = pressed; break;
                        case XK_s: controls.back = pressed; break;
                        case XK_a: controls.left = pressed; break;
                        case XK_d: controls.right = pressed; break;
                        case XK_space:
                            if (!waves.shopping) controls.jump = pressed;
                            break;
                        case XK_Shift_L: controls.descend = pressed; break;
                        case XK_Control_L: controls.sprint = pressed; break;
                        case XK_r:
                        case XK_R:
                            if (pressed && player.reloadIn == 0) {
                                uint8_t held = hotbar[selectedSlot];
                                if (held == ITEM_GUN && player.ammo < playerMagSize(player)) {
                                    player.reloadKind = ITEM_GUN;
                                    player.reloadIn = GUN_RELOAD;
                                } else if (held == ITEM_SHOTGUN && player.shotgunAmmo < SHOTGUN_MAG) {
                                    player.reloadKind = ITEM_SHOTGUN;
                                    player.reloadIn = GUN_RELOAD * 1.25f;
                                } else if (held == ITEM_CROSSBOW && !player.crossbowLoaded) {
                                    player.reloadKind = ITEM_CROSSBOW;
                                    player.reloadIn = 1.4f;
                                }
                            }
                            break;
                        default:
                            if (pressed && !waves.shopping && key >= XK_1 && key < XK_1 + (KeySym)hotbarSize)
                                selectedSlot = (int)(key - XK_1);
                    }
                    break;
                }
                case MotionNotify: {
                    int dx = event.xmotion.x - lastPointerX, dy = event.xmotion.y - lastPointerY;
                    // No XWayland, quando o cursor entra na janela já capturada chega a posição absoluta dele, um salto falso.
                    bool pointerJump = std::abs(dx) > (int)windowWidth / 4 || std::abs(dy) > (int)windowHeight / 4;
                    if (paused) {
                        int hit = pauseButtonAt(pauseNdcX(event.xmotion.x, windowWidth),
                                               pauseNdcY(event.xmotion.y, windowHeight));
                        if (hit >= 0) pauseCursor = hit;
                    } else if (pointerGrabbed && !pointerJump) {
                        mouseDeltaX += dx;
                        mouseDeltaY += dy;
                    }
                    lastPointerX = event.xmotion.x;
                    lastPointerY = event.xmotion.y;
                    break;
                }
                case ButtonPress: {
                    unsigned int button = event.xbutton.button;
                    if (paused) {
                        if (button == Button1) {
                            int hit = pauseButtonAt(pauseNdcX(event.xbutton.x, windowWidth),
                                                    pauseNdcY(event.xbutton.y, windowHeight));
                            if (hit == PAUSE_CONTINUE) paused = false;
                            else if (hit == PAUSE_QUIT) running = false;
                            if (hit >= 0) pauseCursor = hit;
                        }
                        break;
                    }
                    if (waves.shopping) break;
                    if (button == Button4) selectedSlot = (selectedSlot + hotbarSize - 1) % hotbarSize;
                    if (button == Button5) selectedSlot = (selectedSlot + 1) % hotbarSize;
                    if (button == Button1) controls.attack = true;
                    break;
                }
                case ButtonRelease:
                    if (event.xbutton.button == Button1) controls.attack = false;
                    break;
                case ConfigureNotify:
                    if (event.xconfigure.width > 0 && event.xconfigure.height > 0) {
                        windowWidth = (uint32_t)event.xconfigure.width;
                        windowHeight = (uint32_t)event.xconfigure.height;
                        centerX = (int)windowWidth / 2;
                        centerY = (int)windowHeight / 2;
                    }
                    break;
                case FocusIn:
                    hasFocus = true;
                    break;
                case FocusOut:
                    XUngrabPointer(display, CurrentTime);
                    hasFocus = pointerGrabbed = false;
                    controls = {};
                    break;
                case ClientMessage:
                    if ((Atom)event.xclient.data.l[0] == wmDeleteWindow) running = false;
                    break;
            }
        }

        if (paused) {
            if (pointerGrabbed) {
                XUngrabPointer(display, CurrentTime);
                pointerGrabbed = false;
                XUndefineCursor(display, window);
            }
        } else if (hasFocus && !pointerGrabbed) {
            pointerGrabbed = XGrabPointer(display, window, True, PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
                                          GrabModeAsync, GrabModeAsync, window, invisibleCursor, CurrentTime) == GrabSuccess;
            if (pointerGrabbed) {
                Window rootReturn, childReturn;
                int rootX, rootY;
                unsigned int buttonMask;
                XQueryPointer(display, window, &rootReturn, &childReturn, &rootX, &rootY,
                              &lastPointerX, &lastPointerY, &buttonMask);
            }
        }
        if (!paused && pointerGrabbed && (lastPointerX != centerX || lastPointerY != centerY)) {
            XWarpPointer(display, None, window, 0, 0, 0, 0, centerX, centerY);
            lastPointerX = centerX;
            lastPointerY = centerY;
        }

        auto now = std::chrono::steady_clock::now();
        float deltaTime = std::min(std::chrono::duration<float>(now - lastTime).count(), 0.1f);
        lastTime = now;

        if (!paused && !waves.shopping) {
            yaw += mouseDeltaX * 0.003f;
            pitch = std::clamp(pitch - mouseDeltaY * 0.003f, -1.55f, 1.55f);
        }

        Vec3 forward{std::cos(yaw), 0, std::sin(yaw)};
        Vec3 right{-std::sin(yaw), 0, std::cos(yaw)};
        Vec3 wish{0, 0, 0};
        if (paused) {
            controls.attack = false;
            wasAttack = false;
        } else if (!waves.shopping) {
            if (controls.forward) wish = wish + forward;
            if (controls.back) wish = wish - forward;
            if (controls.right) wish = wish + right;
            if (controls.left) wish = wish - right;
            if (dot(wish, wish) > 0) wish = normalize(wish);
            updatePlayer(player, {wish, controls.jump, controls.descend, controls.sprint}, deltaTime);
            tickCombat(player.combat, deltaTime);
            player.attackCooldown = std::max(0.0f, player.attackCooldown - deltaTime);
            player.swing = std::max(0.0f, player.swing - deltaTime);
            player.recoil = std::max(0.0f, player.recoil - deltaTime);
            player.comboWindow = std::max(0.0f, player.comboWindow - deltaTime);
            tickShake(shake, deltaTime);
            if (player.reloadIn > 0) {
                player.reloadIn = std::max(0.0f, player.reloadIn - deltaTime);
                if (player.reloadIn == 0) {
                    if (player.reloadKind == ITEM_SHOTGUN) player.shotgunAmmo = SHOTGUN_MAG;
                    else if (player.reloadKind == ITEM_CROSSBOW) player.crossbowLoaded = true;
                    else player.ammo = playerMagSize(player);
                }
            }
            uint8_t held = hotbar[selectedSlot];
            if (selectedSlot != lastSlot || waves.shopping) {
                if (hotbar[lastSlot] == ITEM_HAMMER || held != ITEM_HAMMER) {
                    player.hammerCharging = false;
                    player.hammerCharge = 0;
                }
            }
            lastSlot = selectedSlot;
            bool tap = controls.attack && !wasAttack && pointerGrabbed;
            bool released = !controls.attack && wasAttack;
            if (pointerGrabbed && held == ITEM_HAMMER) {
                tickHammerCharge(player, deltaTime, controls.attack);
                if (released) {
                    Vec3 eyeNow = player.eye();
                    Vec3 lookNow = lookDirection(yaw, pitch);
                    if (player.attackCooldown == 0) player.swing = 0.32f;
                    AttackResult smash = releaseHammer(player, eyeNow, lookNow, zombies.data(), (int)zombies.size());
                    playSfx(audio, SFX_SWING);
                    player.coins += coinsFromAttack(smash, zombies.data());
                    if (smash.hit) {
                        addTrauma(shake, 0.34f);
                        playSfx(audio, SFX_HIT);
                    }
                }
            }
            if (controls.attack && pointerGrabbed) {
                Vec3 eyeNow = player.eye();
                Vec3 lookNow = lookDirection(yaw, pitch);
                int pelletDmg = std::max(1, (int)(playerGunDamage(player) * 0.4f));
                int boltDmg = std::max(1, (int)(playerGunDamage(player) * 2.2f));
                if (held == ITEM_GUN) {
                    if (player.reloadIn == 0 && player.ammo == 0) {
                        player.reloadKind = ITEM_GUN;
                        player.reloadIn = GUN_RELOAD;
                    } else if (fireGun(eyeNow, lookNow, player.attackCooldown, bullets, playerGunCooldown(player),
                                       playerGunDamage(player), &player.ammo)) {
                        player.recoil = 0.12f;
                        addTrauma(shake, 0.28f);
                        playSfx(audio, SFX_SHOT);
                    }
                } else if (held == ITEM_SHOTGUN) {
                    if (player.reloadIn == 0 && player.shotgunAmmo == 0) {
                        player.reloadKind = ITEM_SHOTGUN;
                        player.reloadIn = GUN_RELOAD * 1.25f;
                    } else if (fireShotgun(eyeNow, lookNow, player.attackCooldown, bullets, playerGunCooldown(player),
                                           pelletDmg, &player.shotgunAmmo)) {
                        player.recoil = 0.16f;
                        addTrauma(shake, 0.34f);
                        playSfx(audio, SFX_SHOT);
                    }
                } else if (held == ITEM_SWORD) {
                    bool heavy = player.comboStep == 1 && player.comboWindow > 0;
                    int dmg = playerSwordDamage(player);
                    float cool = playerSwordCooldown(player);
                    float knock = playerSwordKnockback(player);
                    if (heavy) {
                        dmg = (int)(dmg * 1.4f);
                        cool *= 1.35f;
                        knock *= 1.5f;
                    }
                    if (player.attackCooldown == 0) player.swing = heavy ? 0.32f : 0.25f;
                    AttackResult swingHit =
                        tryMeleeAttack(eyeNow, lookNow, zombies.data(), (int)zombies.size(), true,
                                       player.attackCooldown, dmg, cool, knock);
                    player.coins += coinsFromAttack(swingHit, zombies.data());
                    if (player.attackCooldown == cool) {
                        player.comboStep = heavy ? 0 : 1;
                        player.comboWindow = heavy ? 0 : 0.42f;
                        playSfx(audio, SFX_SWING);
                    }
                    if (swingHit.hit) {
                        addTrauma(shake, heavy ? 0.32f : 0.18f);
                        playSfx(audio, SFX_HIT);
                    }
                } else if (held == ITEM_SPEAR && tap) {
                    if (player.attackCooldown == 0) player.swing = 0.28f;
                    int n = trySpear(eyeNow, lookNow, zombies.data(), (int)zombies.size(), player.attackCooldown,
                                     playerSwordDamage(player), playerSwordCooldown(player),
                                     playerSwordKnockback(player));
                    playSfx(audio, SFX_SWING);
                    for (Zombie& z : zombies) player.coins += coinsForKill(z);
                    if (n > 0) {
                        addTrauma(shake, 0.22f);
                        playSfx(audio, SFX_HIT);
                    }
                } else if (held == ITEM_CROSSBOW && tap) {
                    if (player.reloadIn == 0 && !player.crossbowLoaded) {
                        player.reloadKind = ITEM_CROSSBOW;
                        player.reloadIn = 1.4f;
                    } else if (fireCrossbow(eyeNow, lookNow, player.attackCooldown, bullets, playerGunCooldown(player),
                                            boltDmg, &player.crossbowLoaded)) {
                        player.reloadKind = ITEM_CROSSBOW;
                        player.reloadIn = 1.4f;
                        player.recoil = 0.18f;
                        addTrauma(shake, 0.30f);
                        playSfx(audio, SFX_SHOT);
                    }
                } else if (held == ITEM_BOMB && tap) {
                    if (throwBomb(eyeNow, lookNow, player.attackCooldown, bullets, &player.bombs)) {
                        player.recoil = 0.10f;
                        addTrauma(shake, 0.22f);
                        playSfx(audio, SFX_SHOT);
                    }
                }
            }
            wasAttack = controls.attack;
            int healthBefore = player.combat.health;
            for (Zombie& zombie : zombies) updateZombie(zombie, player, deltaTime, &bullets, &zombies);
            resolveCrowd(zombies, player);
            if (player.combat.health < healthBefore) {
                addTrauma(shake, 0.72f);
                playSfx(audio, SFX_HURT);
            }
            int bulletHits = 0;
            player.coins +=
                updateBullets(bullets, zombies.data(), (int)zombies.size(), deltaTime, &bulletHits, &player);
            if (bulletHits > 0) playSfx(audio, SFX_HIT);
            for (size_t i = 0; i < zombies.size(); i++) {
                if (zombieAlive(zombies[i].combat) || zombies[i].gibbed) continue;
                zombies[i].gibbed = true;
                spawnGibs(gibs, zombies[i]);
                spawnSplitlings(zombies, zombies[i]);
            }
            updateGibs(gibs, deltaTime);
            if (nearCampfire(player.feet) && player.combat.health < player.combat.maxHealth) {
                campfireHealIn -= deltaTime;
                if (campfireHealIn <= 0) {
                    campfireHealIn = CAMPFIRE_HEAL_EVERY;
                    player.combat.health++;
                }
            } else {
                campfireHealIn = CAMPFIRE_HEAL_EVERY;
            }
        } else {
            controls.attack = false;
            wasAttack = false;
            player.hammerCharging = false;
            player.hammerCharge = 0;
            if (waves.shopCursor >= shopRowCount(player)) waves.shopCursor = 0;
        }
        if (!paused) {
            if (player.combat.health <= 0) {
                bullets.clear();
                gibs.clear();
                resetRun(waves, zombies, player);
            } else tickWaves(waves, zombies, player, deltaTime);
        }

        Vec3 eye = player.eye() + shakeOffset(shake);
        Vec3 look = lookDirection(yaw, pitch);
        hasTarget = raycast(eye, look, REACH, target);

        rebuildDirtyChunks();

        titleTimer += deltaTime;
        framesSinceTitle++;
        if (titleTimer >= 1.0f) {
            char title[96];
            snprintf(title, sizeof title, "mine | %d fps | onda %d | %s | %s | hp %d | %d moedas", framesSinceTitle,
                     waves.wave, dayPhaseName(waves.wave),
                     paused ? "pausa" : waves.shopping ? "loja" : waves.fighting ? "lute" : "prepare-se",
                     player.combat.health,
                     player.coins);
            XStoreName(display, window, title);
            titleTimer = 0;
            framesSinceTitle = 0;
        }

        // ---------- Desenho ----------
        VK_CHECK(vkWaitForFences(device, 1, &frameFences[frame], VK_TRUE, UINT64_MAX));
        uint32_t imageIndex;
        VkResult acquireResult = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, imageAvailable[frame], VK_NULL_HANDLE, &imageIndex);
        if (acquireResult != VK_SUCCESS && acquireResult != VK_SUBOPTIMAL_KHR) {
            fprintf(stderr, "vkAcquireNextImageKHR falhou (%d)\n", (int)acquireResult);
            break;
        }
        VK_CHECK(vkResetFences(device, 1, &frameFences[frame]));

        std::vector<Vertex> overlay;
        pushHud(overlay, aspect, player, hotbar, hotbarSize, selectedSlot, waves.wave);
        if (waves.shopping && !paused) pushShop(overlay, aspect, player, waves.wave, waves.shopCursor);
        if (paused) pushPause(overlay, aspect, pauseCursor);
        uint32_t hudVertexCount = (uint32_t)overlay.size();
        if (hasTarget) pushBlockOutline(overlay, target.block);
        uint32_t outlineVertexCount = (uint32_t)overlay.size() - hudVertexCount;
        uint32_t swordVertexStart = (uint32_t)overlay.size();
        uint8_t shown = hotbar[selectedSlot];
        if (shown == ITEM_SWORD) pushSword(overlay, swordViewTransform(player.swing));
        if (shown == ITEM_SPEAR) pushSpear(overlay, swordViewTransform(player.swing));
        if (shown == ITEM_HAMMER) pushHammer(overlay, swordViewTransform(player.swing));
        if (shown == ITEM_GUN) pushGun(overlay, gunViewTransform(player.recoil));
        if (shown == ITEM_SHOTGUN) pushShotgun(overlay, gunViewTransform(player.recoil));
        if (shown == ITEM_CROSSBOW) pushCrossbow(overlay, gunViewTransform(player.recoil));
        if (shown == ITEM_BOMB) pushHeldBomb(overlay, gunViewTransform(player.recoil));
        uint32_t swordVertexCount = (uint32_t)overlay.size() - swordVertexStart;
        if (overlay.size() > OVERLAY_CAPACITY) overlay.resize(OVERLAY_CAPACITY);
        memcpy(overlayBuffers[frame].mapped, overlay.data(), sizeof(Vertex) * overlay.size());

        std::vector<Vertex> entityVertices;
        for (const Zombie& zombie : zombies) pushZombie(entityVertices, zombie);
        for (const Bullet& bullet : bullets) pushBullet(entityVertices, bullet);
        for (const Gib& gib : gibs) pushGib(entityVertices, gib);
        if (!entityVertices.empty())
            memcpy(entityBuffers[frame].mapped, entityVertices.data(), sizeof(Vertex) * entityVertices.size());

        VkCommandBuffer cmd = commandBuffers[frame];
        VK_CHECK(vkResetCommandBuffer(cmd, 0));
        VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VK_CHECK(vkBeginCommandBuffer(cmd, &beginInfo));

        DaySky sky = daySky(waves.wave);
        VkClearValue clearValues[2];
        clearValues[0].color = {{sky.r, sky.g, sky.b, 1.0f}};
        clearValues[1].depthStencil = {1.0f, 0};
        VkRenderPassBeginInfo passBegin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        passBegin.renderPass = renderPass;
        passBegin.framebuffer = framebuffers[imageIndex];
        passBegin.renderArea = {{0, 0}, extent};
        passBegin.clearValueCount = 2;
        passBegin.pClearValues = clearValues;
        vkCmdBeginRenderPass(cmd, &passBegin, VK_SUBPASS_CONTENTS_INLINE);

        VkDeviceSize zeroOffset = 0;
        Mat4 viewProjection = projection * lookAt(eye, look);
        ScenePush worldPush = makeScenePush(viewProjection, sky, false);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);
        vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                           sizeof(ScenePush), &worldPush);
        auto drawChunks = [&](GpuBuffer (&meshes)[CHUNKS_X][CHUNKS_Z]) {
            for (int cx = 0; cx < CHUNKS_X; cx++)
                for (int cz = 0; cz < CHUNKS_Z; cz++) {
                    const GpuBuffer& mesh = meshes[cx][cz];
                    float dx = (cx + 0.5f) * CHUNK_SIZE - eye.x, dz = (cz + 0.5f) * CHUNK_SIZE - eye.z;
                    if (!mesh.buffer || std::sqrt(dx * dx + dz * dz) > RENDER_DISTANCE) continue;
                    vkCmdBindVertexBuffers(cmd, 0, 1, &mesh.buffer, &zeroOffset);
                    vkCmdDraw(cmd, mesh.vertexCount, 1, 0, 0);
                }
        };
        drawChunks(opaqueMeshes);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline);
        if (!entityVertices.empty()) {
            vkCmdBindVertexBuffers(cmd, 0, 1, &entityBuffers[frame].buffer, &zeroOffset);
            vkCmdDraw(cmd, (uint32_t)entityVertices.size(), 1, 0, 0);
        }
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, waterPipeline);
        drawChunks(waterMeshes);

        vkCmdBindVertexBuffers(cmd, 0, 1, &overlayBuffers[frame].buffer, &zeroOffset);
        if (outlineVertexCount > 0) {
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, linePipeline);
            vkCmdDraw(cmd, outlineVertexCount, 1, hudVertexCount, 0);
            vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, trianglePipeline);
        }
        if (swordVertexCount > 0) {
            ScenePush gunPush = makeScenePush(projection, sky, true);
            vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                               sizeof(ScenePush), &gunPush);
            vkCmdDraw(cmd, swordVertexCount, 1, swordVertexStart, 0);
        }
        ScenePush hudPush = makeScenePush(screenSpace, sky, true);
        vkCmdPushConstants(cmd, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                           sizeof(ScenePush), &hudPush);
        vkCmdDraw(cmd, hudVertexCount, 1, 0, 0);

        vkCmdEndRenderPass(cmd);
        VK_CHECK(vkEndCommandBuffer(cmd));

        VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = &imageAvailable[frame];
        submitInfo.pWaitDstStageMask = &waitStage;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &cmd;
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = &renderFinished[imageIndex];
        VK_CHECK(vkQueueSubmit(queue, 1, &submitInfo, frameFences[frame]));

        VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinished[imageIndex];
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = &swapchain;
        presentInfo.pImageIndices = &imageIndex;
        vkQueuePresentKHR(queue, &presentInfo);

        frame = (frame + 1) % FRAMES_IN_FLIGHT;
    }

    shutdownAudio(audio);
    // O SO libera os recursos Vulkan e X11 ao encerrar o processo.
    vkDeviceWaitIdle(device);
    return 0;
}
