#include "gfx/renderer.h"
#include "gfx/vk.h"

#include <SDL.h>
#include <SDL_vulkan.h>
#include <cmath>

#define VK_DEFINE(f) PFN_##f f = nullptr;
VK_GLOBAL_FUNCS(VK_DEFINE)
VK_INSTANCE_FUNCS(VK_DEFINE)
VK_DEVICE_FUNCS(VK_DEFINE)

namespace {
const u32 kSpriteVert[] = {
#include "shaders/sprite.vert.inc"
};
const u32 kFxFrag[] = {
#include "shaders/fx.frag.inc"
};
const u32 kSpriteFrag[] = {
#include "shaders/sprite.frag.inc"
};
const u32 kScreenVert[] = {
#include "shaders/screen.vert.inc"
};
const u32 kEasuFrag[] = {
#include "shaders/easu.frag.inc"
};
const u32 kSmoothFrag[] = {
#include "shaders/smooth.frag.inc"
};
const u32 kBlurFrag[] = {
#include "shaders/blur.frag.inc"
};
const u32 kFinalFrag[] = {
#include "shaders/final.frag.inc"
};
const u32 kPresentFrag[] = {
#include "shaders/present.frag.inc"
};

constexpr int kFrames = 2, kPaletteRows = 4096;
constexpr VkFormat kTargetFormat = VK_FORMAT_R8G8B8A8_UNORM;
constexpr u32 kMaxQuads = 72000, kUiQuads = 24000; // a camada de detalhe e a interface têm lugar garantido no fim

#ifdef _WIN32
// VK_EXT_full_screen_exclusive, sem puxar o windows.h. Sem isto alguns drivers tomam a tela só para o jogo
// quando a janela a cobre: a captura de tela sai preta e a troca de janela pisca.
struct FullScreenInfo {
	VkStructureType sType = VkStructureType(1000255000);
	const void *pNext = nullptr;
	int policy = 2; // VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT
};
#endif

struct PushData {
	float v[20];
};
} // namespace

struct Renderer::Impl {
	Renderer &r;
	explicit Impl(Renderer &o) : r(o) {}

	struct Memory {
		VkDeviceMemory mem = VK_NULL_HANDLE;
		VkDeviceSize size = 0, used = 0;
		u32 type = 0;
	};
	struct Tex {
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkDeviceMemory own = VK_NULL_HANDLE; // memória só dela
		VkDescriptorSet set = VK_NULL_HANDLE;
		int w = 0, h = 0;
		Format format = R8;
		bool lasting = false, live = false;
	};
	struct Target {
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkDeviceMemory mem = VK_NULL_HANDLE;
		VkFramebuffer fb = VK_NULL_HANDLE;
		VkDescriptorSet nearest = VK_NULL_HANDLE, linear = VK_NULL_HANDLE;
		int w = 0, h = 0;
	};
	struct Buffer {
		VkBuffer buf = VK_NULL_HANDLE;
		VkDeviceMemory mem = VK_NULL_HANDLE;
		void *map = nullptr;
		VkDeviceSize size = 0;
	};
	struct Frame {
		VkCommandPool pool = VK_NULL_HANDLE;
		VkCommandBuffer upload = VK_NULL_HANDLE, draw = VK_NULL_HANDLE;
		VkSemaphore acquired = VK_NULL_HANDLE;
		VkFence fence = VK_NULL_HANDLE;
		Buffer verts;
		VkDeviceSize vertAt = 0;
		std::vector<Buffer> staging;
		std::vector<std::function<void()>> trash;
	};

	SDL_Window *window = nullptr;
	VkInstance instance = VK_NULL_HANDLE;
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	VkPhysicalDevice phys = VK_NULL_HANDLE;
	VkPhysicalDeviceProperties props {};
	VkPhysicalDeviceMemoryProperties memProps {};
	VkDevice dev = VK_NULL_HANDLE;
	VkQueue queue = VK_NULL_HANDLE;
	u32 family = 0;
	VkSwapchainKHR swap = VK_NULL_HANDLE;
	VkFormat swapFormat = VK_FORMAT_R8G8B8A8_UNORM;
	std::vector<VkImage> swapImages;
	std::vector<VkImageView> swapViews;
	std::vector<VkFramebuffer> swapFbs;
	std::vector<VkSemaphore> rendered; // um por imagem da cadeia
	Target offscreen;                  // no lugar da cadeia, sem janela
	bool vsync = true, dirty = false, active = false, canCapture = true;
	u32 imageIndex = 0;

	VkSampler nearest = VK_NULL_HANDLE, linear = VK_NULL_HANDLE;
	VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
	std::vector<VkDescriptorPool> pools;
	VkPipelineLayout layout = VK_NULL_HANDLE;
	VkRenderPass passTarget = VK_NULL_HANDLE, passSwap = VK_NULL_HANDLE;
	VkPipeline fxWorld = VK_NULL_HANDLE;
	bool fxAbove = false; // os efeitos saem na camada de detalhe, e não no mapa
	VkPipeline spriteCut = VK_NULL_HANDLE, spriteWorld = VK_NULL_HANDLE, spriteUi = VK_NULL_HANDLE, easu = VK_NULL_HANDLE, smooth = VK_NULL_HANDLE, blur = VK_NULL_HANDLE, final_ = VK_NULL_HANDLE;
	VkPipeline finalCanvas = VK_NULL_HANDLE, present = VK_NULL_HANDLE; // quando a resolução escolhida não é a da tela
	Frame frames[kFrames];
	int frame = 0;
	Buffer indices;
	std::vector<Tex> tex;
	std::vector<int> freeTex;
	std::vector<Memory> matchMem;
	TexId palette = 0;
	std::unordered_map<u64, int> rowCache;
	Target world, smoothed, upscaled, glowA, glowB, canvas;
	Target detail; // sprites de alta resolução, já no tamanho da tela
	bool sharedScreen = false; // dá para pedir ao driver que não tome a tela inteira

	enum Pass { None, World, Ui } pass = None;
	bool worldDrawn = false;
	VideoOptions opt;
	float viewX = 0, viewY = 0, fracX = 0, fracY = 0;
	int viewW = 0, viewH = 0, mapW = 1, mapH = 1;
	float time = 0;
	TexId groundTex = 0;

	bool fail(const char *what, VkResult v = VK_SUCCESS)
	{
		r.error = v == VK_SUCCESS ? std::string(what) : fmt("%s (Vulkan %d)", what, int(v));
		logf("video: %s", r.error.c_str());
		return false;
	}

	u32 memoryType(u32 bits, VkMemoryPropertyFlags want) const
	{
		for (u32 i = 0; i < memProps.memoryTypeCount; i++)
			if ((bits >> i & 1) && (memProps.memoryTypes[i].propertyFlags & want) == want) return i;
		for (u32 i = 0; i < memProps.memoryTypeCount; i++)
			if (bits >> i & 1) return i;
		return 0;
	}

	bool makeBuffer(Buffer &b, VkDeviceSize size, VkBufferUsageFlags usage)
	{
		VkBufferCreateInfo ci { VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
		ci.size = size;
		ci.usage = usage;
		if (vkCreateBuffer(dev, &ci, nullptr, &b.buf) != VK_SUCCESS) return false;
		VkMemoryRequirements q;
		vkGetBufferMemoryRequirements(dev, b.buf, &q);
		VkMemoryAllocateInfo ai { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		ai.allocationSize = q.size;
		ai.memoryTypeIndex = memoryType(q.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
		if (vkAllocateMemory(dev, &ai, nullptr, &b.mem) != VK_SUCCESS) return false;
		vkBindBufferMemory(dev, b.buf, b.mem, 0);
		b.size = size;
		return vkMapMemory(dev, b.mem, 0, VK_WHOLE_SIZE, 0, &b.map) == VK_SUCCESS;
	}
	void freeBuffer(Buffer &b)
	{
		if (b.buf) vkDestroyBuffer(dev, b.buf, nullptr);
		if (b.mem) vkFreeMemory(dev, b.mem, nullptr);
		b = {};
	}

	VkDescriptorSet makeSet(VkImageView view, VkSampler sampler)
	{
		VkDescriptorSet s = VK_NULL_HANDLE;
		VkDescriptorSetAllocateInfo ai { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };
		ai.descriptorSetCount = 1;
		ai.pSetLayouts = &setLayout;
		for (size_t i = 0; i <= pools.size(); i++) {
			if (i == pools.size()) {
				VkDescriptorPoolSize ps { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 512 };
				VkDescriptorPoolCreateInfo pc { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
				pc.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
				pc.maxSets = 512;
				pc.poolSizeCount = 1;
				pc.pPoolSizes = &ps;
				VkDescriptorPool p;
				if (vkCreateDescriptorPool(dev, &pc, nullptr, &p) != VK_SUCCESS) return VK_NULL_HANDLE;
				pools.push_back(p);
			}
			ai.descriptorPool = pools[i];
			if (vkAllocateDescriptorSets(dev, &ai, &s) == VK_SUCCESS) {
				poolOf[s] = pools[i];
				break;
			}
		}
		VkDescriptorImageInfo ii { sampler, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
		VkWriteDescriptorSet w { VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };
		w.dstSet = s;
		w.descriptorCount = 1;
		w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
		w.pImageInfo = &ii;
		vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);
		return s;
	}
	std::unordered_map<VkDescriptorSet, VkDescriptorPool> poolOf;
	void freeSet(VkDescriptorSet s)
	{
		auto it = poolOf.find(s);
		if (it == poolOf.end()) return;
		vkFreeDescriptorSets(dev, it->second, 1, &s);
		poolOf.erase(it);
	}

	bool makeImage(VkImage &img, VkFormat f, int w, int h, VkImageUsageFlags usage)
	{
		VkImageCreateInfo ci { VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
		ci.imageType = VK_IMAGE_TYPE_2D;
		ci.format = f;
		ci.extent = { u32(w), u32(h), 1 };
		ci.mipLevels = ci.arrayLayers = 1;
		ci.samples = VK_SAMPLE_COUNT_1_BIT;
		ci.tiling = VK_IMAGE_TILING_OPTIMAL;
		ci.usage = usage;
		return vkCreateImage(dev, &ci, nullptr, &img) == VK_SUCCESS;
	}
	VkImageView makeView(VkImage img, VkFormat f)
	{
		VkImageViewCreateInfo vi { VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
		vi.image = img;
		vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
		vi.format = f;
		vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		VkImageView v = VK_NULL_HANDLE;
		vkCreateImageView(dev, &vi, nullptr, &v);
		return v;
	}

	bool makeTarget(Target &t, int w, int h)
	{
		if (t.w == w && t.h == h && t.image) return true;
		freeTarget(t);
		if (!makeImage(t.image, kTargetFormat, w, h, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) return false;
		VkMemoryRequirements q;
		vkGetImageMemoryRequirements(dev, t.image, &q);
		VkMemoryAllocateInfo ai { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
		ai.allocationSize = q.size;
		ai.memoryTypeIndex = memoryType(q.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		if (vkAllocateMemory(dev, &ai, nullptr, &t.mem) != VK_SUCCESS) return false;
		vkBindImageMemory(dev, t.image, t.mem, 0);
		t.view = makeView(t.image, kTargetFormat);
		VkFramebufferCreateInfo fi { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
		fi.renderPass = passTarget;
		fi.attachmentCount = 1;
		fi.pAttachments = &t.view;
		fi.width = u32(w), fi.height = u32(h), fi.layers = 1;
		if (vkCreateFramebuffer(dev, &fi, nullptr, &t.fb) != VK_SUCCESS) return false;
		t.nearest = makeSet(t.view, nearest);
		t.linear = makeSet(t.view, linear);
		t.w = w, t.h = h;
		return true;
	}
	void freeTarget(Target &t)
	{
		if (!t.image) return;
		Target old = t;
		t = {};
		later([this, old] {
			freeSet(old.nearest), freeSet(old.linear);
			vkDestroyFramebuffer(dev, old.fb, nullptr);
			vkDestroyImageView(dev, old.view, nullptr);
			vkDestroyImage(dev, old.image, nullptr);
			vkFreeMemory(dev, old.mem, nullptr);
		});
	}
	void later(std::function<void()> f) { frames[frame].trash.push_back(std::move(f)); }

	bool makeRenderPass(VkRenderPass &rp, VkFormat f, VkImageLayout last, bool clear)
	{
		VkAttachmentDescription a {};
		a.format = f;
		a.samples = VK_SAMPLE_COUNT_1_BIT;
		a.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		a.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		a.finalLayout = last;
		VkAttachmentReference ref { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
		VkSubpassDescription sub {};
		sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		sub.colorAttachmentCount = 1;
		sub.pColorAttachments = &ref;
		VkSubpassDependency dep[2] {};
		dep[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		dep[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		dep[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dep[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		dep[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
		dep[1].srcSubpass = 0;
		dep[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		dep[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dep[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
		dep[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		dep[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
		dep[0].dstSubpass = 0;
		VkRenderPassCreateInfo ci { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
		ci.attachmentCount = 1;
		ci.pAttachments = &a;
		ci.subpassCount = 1;
		ci.pSubpasses = &sub;
		ci.dependencyCount = 2;
		ci.pDependencies = dep;
		return vkCreateRenderPass(dev, &ci, nullptr, &rp) == VK_SUCCESS;
	}

	template <size_t N> VkShaderModule module(const u32 (&code)[N])
	{
		VkShaderModuleCreateInfo ci { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
		ci.codeSize = N * 4;
		ci.pCode = code;
		VkShaderModule m = VK_NULL_HANDLE;
		vkCreateShaderModule(dev, &ci, nullptr, &m);
		return m;
	}

	VkPipeline pipeline(VkShaderModule vs, VkShaderModule fs, VkRenderPass rp, bool sprites, bool cut = false)
	{
		VkPipelineShaderStageCreateInfo st[2] {};
		for (int i = 0; i < 2; i++) {
			st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			st[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
			st[i].module = i ? fs : vs;
			st[i].pName = "main";
		}
		VkVertexInputBindingDescription bind { 0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX };
		VkVertexInputAttributeDescription at[4] = {
			{ 0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, x) }, { 1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, u) },
			{ 2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vertex, c) }, { 3, 0, VK_FORMAT_R32_UINT, offsetof(Vertex, mode) } };
		VkPipelineVertexInputStateCreateInfo vi { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
		if (sprites) {
			vi.vertexBindingDescriptionCount = 1, vi.pVertexBindingDescriptions = &bind;
			vi.vertexAttributeDescriptionCount = 4, vi.pVertexAttributeDescriptions = at;
		}
		VkPipelineInputAssemblyStateCreateInfo ia { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
		ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		VkPipelineViewportStateCreateInfo vp { VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
		vp.viewportCount = vp.scissorCount = 1;
		VkPipelineRasterizationStateCreateInfo rs { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
		rs.polygonMode = VK_POLYGON_MODE_FILL;
		rs.cullMode = VK_CULL_MODE_NONE;
		rs.lineWidth = 1;
		VkPipelineMultisampleStateCreateInfo ms { VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
		ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
		VkPipelineColorBlendAttachmentState ba {};
		ba.colorWriteMask = 15;
		ba.blendEnable = sprites;
		ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = cut ? VK_BLEND_FACTOR_ZERO : VK_BLEND_FACTOR_ONE;
		ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		VkPipelineColorBlendStateCreateInfo cb { VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
		cb.attachmentCount = 1;
		cb.pAttachments = &ba;
		VkDynamicState dyn[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
		VkPipelineDynamicStateCreateInfo dy { VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO };
		dy.dynamicStateCount = 2;
		dy.pDynamicStates = dyn;
		VkGraphicsPipelineCreateInfo ci { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
		ci.stageCount = 2;
		ci.pStages = st;
		ci.pVertexInputState = &vi;
		ci.pInputAssemblyState = &ia;
		ci.pViewportState = &vp;
		ci.pRasterizationState = &rs;
		ci.pMultisampleState = &ms;
		ci.pColorBlendState = &cb;
		ci.pDynamicState = &dy;
		ci.layout = layout;
		ci.renderPass = rp;
		VkPipeline p = VK_NULL_HANDLE;
		vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &ci, nullptr, &p);
		return p;
	}

	bool createInstance()
	{
		auto get = window || SDL_Vulkan_LoadLibrary(nullptr) == 0 ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr()) : nullptr;
		if (!get) return fail("o aparelho nao tem Vulkan");
#define VK_LOAD(f) f = reinterpret_cast<PFN_##f>(get(VK_NULL_HANDLE, #f));
		VK_GLOBAL_FUNCS(VK_LOAD)
#undef VK_LOAD
		std::vector<const char *> ext;
		if (window) {
			unsigned n = 0;
			SDL_Vulkan_GetInstanceExtensions(window, &n, nullptr);
			ext.resize(n);
			SDL_Vulkan_GetInstanceExtensions(window, &n, ext.data());
#ifdef _WIN32
			u32 m = 0;
			vkEnumerateInstanceExtensionProperties(nullptr, &m, nullptr);
			std::vector<VkExtensionProperties> all(m);
			vkEnumerateInstanceExtensionProperties(nullptr, &m, all.data());
			int found = 0;
			for (const char *name : { "VK_KHR_get_surface_capabilities2", "VK_KHR_get_physical_device_properties2" })
				for (auto &e : all)
					if (!strcmp(e.extensionName, name)) ext.push_back(name), found++;
			sharedScreen = found == 2;
#endif
		}
		VkApplicationInfo app { VK_STRUCTURE_TYPE_APPLICATION_INFO };
		app.pApplicationName = app.pEngineName = "Etheria";
		app.apiVersion = VK_API_VERSION_1_0;
		VkInstanceCreateInfo ci { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
		ci.pApplicationInfo = &app;
		ci.enabledExtensionCount = u32(ext.size());
		ci.ppEnabledExtensionNames = ext.data();
		if (VkResult v = vkCreateInstance(&ci, nullptr, &instance); v != VK_SUCCESS) return fail("nao foi possivel iniciar o Vulkan", v);
#define VK_LOAD(f) f = reinterpret_cast<PFN_##f>(get(instance, #f));
		VK_INSTANCE_FUNCS(VK_LOAD)
#undef VK_LOAD
		return true;
	}

	bool createSurface()
	{
		if (!window) return true;
		if (!SDL_Vulkan_CreateSurface(window, instance, &surface)) return fail(SDL_GetError());
		return true;
	}

	bool createDevice()
	{
		u32 n = 0;
		vkEnumeratePhysicalDevices(instance, &n, nullptr);
		std::vector<VkPhysicalDevice> all(n);
		vkEnumeratePhysicalDevices(instance, &n, all.data());
		int best = -1;
		for (VkPhysicalDevice p : all) {
			VkPhysicalDeviceProperties pr;
			vkGetPhysicalDeviceProperties(p, &pr);
			u32 qn = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(p, &qn, nullptr);
			std::vector<VkQueueFamilyProperties> q(qn);
			vkGetPhysicalDeviceQueueFamilyProperties(p, &qn, q.data());
			for (u32 i = 0; i < qn; i++) {
				if (!(q[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
				VkBool32 ok = VK_TRUE;
				if (surface) vkGetPhysicalDeviceSurfaceSupportKHR(p, i, surface, &ok);
				if (!ok) continue;
				int score = pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : pr.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
				if (score > best) best = score, phys = p, family = i, props = pr;
				break;
			}
		}
		if (!phys) return fail("nenhuma placa com Vulkan serve");
		r.deviceName = props.deviceName;
		r.maxView_ = int(props.limits.maxImageDimension2D) - 2;
		vkGetPhysicalDeviceMemoryProperties(phys, &memProps);
		float pri = 1;
		VkDeviceQueueCreateInfo qi { VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
		qi.queueFamilyIndex = family;
		qi.queueCount = 1;
		qi.pQueuePriorities = &pri;
		const char *ext[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME, "VK_EXT_full_screen_exclusive" };
		if (sharedScreen) {
			vkEnumerateDeviceExtensionProperties(phys, nullptr, &n, nullptr);
			std::vector<VkExtensionProperties> have(n);
			vkEnumerateDeviceExtensionProperties(phys, nullptr, &n, have.data());
			sharedScreen = std::any_of(have.begin(), have.end(), [&](const VkExtensionProperties &e) { return !strcmp(e.extensionName, ext[1]); });
		}
		VkDeviceCreateInfo ci { VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
		ci.queueCreateInfoCount = 1;
		ci.pQueueCreateInfos = &qi;
		ci.enabledExtensionCount = !window ? 0 : sharedScreen ? 2 : 1;
		ci.ppEnabledExtensionNames = ext;
		if (VkResult v = vkCreateDevice(phys, &ci, nullptr, &dev); v != VK_SUCCESS) return fail("a placa recusou o Vulkan", v);
#define VK_LOAD(f) f = reinterpret_cast<PFN_##f>(vkGetDeviceProcAddr(dev, #f));
		VK_DEVICE_FUNCS(VK_LOAD)
#undef VK_LOAD
		vkGetDeviceQueue(dev, family, 0, &queue);
		return true;
	}

	bool createCommon()
	{
		VkSamplerCreateInfo si { VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
		si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		vkCreateSampler(dev, &si, nullptr, &nearest);
		si.magFilter = si.minFilter = VK_FILTER_LINEAR;
		vkCreateSampler(dev, &si, nullptr, &linear);
		VkDescriptorSetLayoutBinding b { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr };
		VkDescriptorSetLayoutCreateInfo li { VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
		li.bindingCount = 1;
		li.pBindings = &b;
		vkCreateDescriptorSetLayout(dev, &li, nullptr, &setLayout);
		VkDescriptorSetLayout sets[3] = { setLayout, setLayout, setLayout };
		VkPushConstantRange pr { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushData) };
		VkPipelineLayoutCreateInfo pl { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
		pl.setLayoutCount = 3;
		pl.pSetLayouts = sets;
		pl.pushConstantRangeCount = 1;
		pl.pPushConstantRanges = &pr;
		if (vkCreatePipelineLayout(dev, &pl, nullptr, &layout) != VK_SUCCESS) return fail("layout");
		if (!makeRenderPass(passTarget, kTargetFormat, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, true)) return fail("passe");
		for (Frame &f : frames) {
			VkCommandPoolCreateInfo ci { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
			ci.queueFamilyIndex = family;
			vkCreateCommandPool(dev, &ci, nullptr, &f.pool);
			VkCommandBufferAllocateInfo ai { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
			ai.commandPool = f.pool;
			ai.commandBufferCount = 1;
			vkAllocateCommandBuffers(dev, &ai, &f.upload);
			vkAllocateCommandBuffers(dev, &ai, &f.draw);
			VkSemaphoreCreateInfo se { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			vkCreateSemaphore(dev, &se, nullptr, &f.acquired);
			VkFenceCreateInfo fe { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT };
			vkCreateFence(dev, &fe, nullptr, &f.fence);
			if (!makeBuffer(f.verts, kMaxQuads * 4 * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) return fail("memoria de video");
		}
		if (!makeBuffer(indices, 16384 * 6 * 2, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) return fail("memoria de video");
		u16 *ix = static_cast<u16 *>(indices.map);
		for (u32 q = 0; q < 16384; q++) {
			const u16 o[6] = { 0, 1, 2, 2, 1, 3 };
			for (u32 k = 0; k < 6; k++) *ix++ = u16(q * 4 + o[k]);
		}
		beginUploads();
		return true;
	}

	bool createPipelines(VkRenderPass screenPass)
	{
		VkShaderModule sv = module(kSpriteVert), sf = module(kSpriteFrag), xf = module(kFxFrag), qv = module(kScreenVert), ef = module(kEasuFrag), mf = module(kSmoothFrag), bf = module(kBlurFrag), ff = module(kFinalFrag), pf = module(kPresentFrag);
		if (!spriteWorld) {
			spriteWorld = pipeline(sv, sf, passTarget, true);
			spriteCut = pipeline(sv, sf, passTarget, true, true);
			fxWorld = pipeline(sv, xf, passTarget, true);
			easu = pipeline(qv, ef, passTarget, false);
			smooth = pipeline(qv, mf, passTarget, false);
			blur = pipeline(qv, bf, passTarget, false);
			finalCanvas = pipeline(qv, ff, passTarget, false);
		}
		if (!spriteUi) {
			spriteUi = pipeline(sv, sf, screenPass, true);
			final_ = pipeline(qv, ff, screenPass, false);
			present = pipeline(qv, pf, screenPass, false);
		}
		for (VkShaderModule m : { sv, sf, xf, qv, ef, mf, bf, ff, pf }) vkDestroyShaderModule(dev, m, nullptr);
		return spriteWorld && spriteCut && fxWorld && easu && smooth && blur && spriteUi && final_ && finalCanvas && present ? true : fail("a placa recusou os sombreadores");
	}

	void destroySwapchain()
	{
		for (VkFramebuffer f : swapFbs) vkDestroyFramebuffer(dev, f, nullptr);
		for (VkImageView v : swapViews) vkDestroyImageView(dev, v, nullptr);
		for (VkSemaphore s : rendered) vkDestroySemaphore(dev, s, nullptr);
		swapFbs.clear(), swapViews.clear(), rendered.clear(), swapImages.clear();
		if (swap) vkDestroySwapchainKHR(dev, swap, nullptr);
		swap = VK_NULL_HANDLE;
	}

	bool createSwapchain()
	{
		vkDeviceWaitIdle(dev);
		destroySwapchain();
		VkSurfaceCapabilitiesKHR cap;
		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(phys, surface, &cap) != VK_SUCCESS) return false;
		VkExtent2D ex = cap.currentExtent;
		if (ex.width == 0xFFFFFFFF) {
			int w, h;
			SDL_Vulkan_GetDrawableSize(window, &w, &h);
			ex = { u32(w), u32(h) };
		}
		if (!ex.width || !ex.height) return false; // minimizado
		u32 n = 0;
		vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &n, nullptr);
		std::vector<VkSurfaceFormatKHR> fm(n);
		vkGetPhysicalDeviceSurfaceFormatsKHR(phys, surface, &n, fm.data());
		VkSurfaceFormatKHR pick = fm.empty() ? VkSurfaceFormatKHR { VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR } : fm[0];
		for (auto &f : fm)
			if (f.format == VK_FORMAT_R8G8B8A8_UNORM || f.format == VK_FORMAT_B8G8R8A8_UNORM) {
				pick = f;
				break;
			}
		vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &n, nullptr);
		std::vector<VkPresentModeKHR> pm(n);
		vkGetPhysicalDeviceSurfacePresentModesKHR(phys, surface, &n, pm.data());
		VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
		if (!vsync)
			for (VkPresentModeKHR want : { VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR })
				if (std::find(pm.begin(), pm.end(), want) != pm.end()) mode = want;
		VkSwapchainCreateInfoKHR ci { VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
		ci.surface = surface;
		ci.minImageCount = std::max(3u, cap.minImageCount);
		if (cap.maxImageCount) ci.minImageCount = std::min(ci.minImageCount, cap.maxImageCount);
		ci.imageFormat = pick.format;
		ci.imageColorSpace = pick.colorSpace;
		ci.imageExtent = ex;
		ci.imageArrayLayers = 1;
		canCapture = (cap.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
		ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (canCapture ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
		// No Android a imagem é desenhada em pé e o sistema gira: mais simples e sem erro de toque.
		ci.preTransform = (cap.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : cap.currentTransform;
		ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		for (VkCompositeAlphaFlagBitsKHR a : { VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR })
			if (cap.supportedCompositeAlpha & a) ci.compositeAlpha = a;
		ci.presentMode = mode;
		ci.clipped = VK_TRUE;
#ifdef _WIN32
		FullScreenInfo shared;
		if (sharedScreen) ci.pNext = &shared;
#endif
		if (VkResult v = vkCreateSwapchainKHR(dev, &ci, nullptr, &swap); v != VK_SUCCESS) return fail("nao foi possivel usar a tela", v);
		if (!passSwap || swapFormat != pick.format) {
			if (passSwap) vkDestroyRenderPass(dev, passSwap, nullptr);
			for (VkPipeline *p : { &spriteUi, &final_, &present }) {
				if (*p) vkDestroyPipeline(dev, *p, nullptr);
				*p = VK_NULL_HANDLE;
			}
			swapFormat = pick.format;
			if (!makeRenderPass(passSwap, swapFormat, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, true)) return false;
		}
		vkGetSwapchainImagesKHR(dev, swap, &n, nullptr);
		swapImages.resize(n);
		vkGetSwapchainImagesKHR(dev, swap, &n, swapImages.data());
		for (VkImage i : swapImages) {
			swapViews.push_back(makeView(i, swapFormat));
			VkFramebufferCreateInfo fi { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
			fi.renderPass = passSwap;
			fi.attachmentCount = 1;
			fi.pAttachments = &swapViews.back();
			fi.width = ex.width, fi.height = ex.height, fi.layers = 1;
			VkFramebuffer fb;
			vkCreateFramebuffer(dev, &fi, nullptr, &fb);
			swapFbs.push_back(fb);
			VkSemaphoreCreateInfo se { VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
			VkSemaphore s;
			vkCreateSemaphore(dev, &se, nullptr, &s);
			rendered.push_back(s);
		}
		r.width_ = int(ex.width), r.height_ = int(ex.height);
		dirty = false;
		return true;
	}

	void beginUploads()
	{
		VkCommandBufferBeginInfo bi { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
		bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		vkBeginCommandBuffer(frames[frame].upload, &bi);
	}

	/// Envia já o que estiver na fila de cópias (fora de um quadro).
	void flushUploads()
	{
		Frame &f = frames[frame];
		vkEndCommandBuffer(f.upload);
		VkSubmitInfo si { VK_STRUCTURE_TYPE_SUBMIT_INFO };
		si.commandBufferCount = 1;
		si.pCommandBuffers = &f.upload;
		vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
		vkQueueWaitIdle(queue);
		vkResetCommandPool(dev, f.pool, 0);
		for (auto &s : f.staging) freeBuffer(s);
		f.staging.clear();
		beginUploads();
	}

	void barrier(VkCommandBuffer cb, VkImage img, VkImageLayout a, VkImageLayout b, VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags ds)
	{
		VkImageMemoryBarrier m { VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
		m.srcAccessMask = sa, m.dstAccessMask = da;
		m.oldLayout = a, m.newLayout = b;
		m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		m.image = img;
		m.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
		vkCmdPipelineBarrier(cb, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &m);
	}

	void copyIn(Tex &t, int x, int y, int w, int h, const void *pixels, bool fresh)
	{
		static const int bpp[] = { 1, 2, 4 };
		VkDeviceSize size = VkDeviceSize(w) * VkDeviceSize(h) * VkDeviceSize(bpp[t.format]);
		Buffer s;
		if (!makeBuffer(s, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT)) return;
		memcpy(s.map, pixels, size);
		Frame &f = frames[frame];
		barrier(f.upload, t.image, fresh ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		    fresh ? 0 : VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, fresh ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		VkBufferImageCopy c {};
		c.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		c.imageOffset = { x, y, 0 };
		c.imageExtent = { u32(w), u32(h), 1 };
		vkCmdCopyBufferToImage(f.upload, s.buf, t.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
		barrier(f.upload, t.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
		    VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		f.staging.push_back(s);
	}

	void setView(VkCommandBuffer cb, int w, int h)
	{
		VkViewport vp { 0, 0, float(w), float(h), 0, 1 };
		VkRect2D sc { { 0, 0 }, { u32(w), u32(h) } };
		vkCmdSetViewport(cb, 0, 1, &vp);
		vkCmdSetScissor(cb, 0, 1, &sc);
	}
	void beginPass(VkCommandBuffer cb, VkRenderPass rp, VkFramebuffer fb, int w, int h, float alpha = 1)
	{
		VkClearValue cv {};
		cv.color.float32[3] = alpha;
		VkRenderPassBeginInfo bi { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
		bi.renderPass = rp;
		bi.framebuffer = fb;
		bi.renderArea.extent = { u32(w), u32(h) };
		bi.clearValueCount = 1;
		bi.pClearValues = &cv;
		vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
		setView(cb, w, h);
	}
	void bind(VkCommandBuffer cb, u32 slot, VkDescriptorSet s) { vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, slot, 1, &s, 0, nullptr); }
	void push(VkCommandBuffer cb, const PushData &p) { vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof p, &p); }
	void screenQuad(VkCommandBuffer cb, VkPipeline p, VkDescriptorSet a, VkDescriptorSet b, const PushData &d, VkDescriptorSet c = VK_NULL_HANDLE)
	{
		vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
		bind(cb, 0, a);
		bind(cb, 1, b);
		bind(cb, 2, c ? c : a);
		push(cb, d);
		vkCmdDraw(cb, 3, 1, 0, 0);
	}
	VkRenderPass screenPass() const { return window ? passSwap : passTarget; }
	VkFramebuffer screenFb() const { return window ? swapFbs[imageIndex] : offscreen.fb; }
	VkImage screenImage() const { return window ? swapImages[imageIndex] : offscreen.image; }
};

// ---------------------------------------------------------------- vida

Renderer::Renderer() = default;
Renderer::~Renderer() { shutdown(); }

bool Renderer::init(SDL_Window *window, int w, int h, bool vsync)
{
	d = std::make_unique<Impl>(*this);
	d->window = window;
	d->vsync = vsync;
	if (!d->createInstance() || !d->createSurface() || !d->createDevice() || !d->createCommon()) return false;
	if (window) {
		if (!d->createSwapchain() && !error.empty()) return false;
	} else {
		width_ = w, height_ = h;
		if (!d->makeTarget(d->offscreen, w, h)) return d->fail("imagem de saida");
	}
	if (d->screenPass() && !d->createPipelines(d->screenPass())) return false;
	u32 white = 0xFFFFFFFF;
	texture(1, 1, RGBA8, &white, false, true); // id 0
	std::vector<u32> none(256 * kPaletteRows, 0);
	d->palette = texture(256, kPaletteRows, RGBA8, none.data(), false, true);
	logf("video: %s, %dx%d", deviceName.c_str(), width_, height_);
	return true;
}

void Renderer::shutdown()
{
	if (!d) return;
	Impl &v = *d;
	if (v.dev) {
		vkDeviceWaitIdle(v.dev);
		for (Impl::Target *t : { &v.world, &v.smoothed, &v.upscaled, &v.detail, &v.glowA, &v.glowB, &v.offscreen }) v.freeTarget(*t);
		for (Impl::Tex &t : v.tex)
			if (t.live) {
				vkDestroyImageView(v.dev, t.view, nullptr);
				vkDestroyImage(v.dev, t.image, nullptr);
				if (t.own) vkFreeMemory(v.dev, t.own, nullptr);
			}
		for (Impl::Memory &m : v.matchMem) vkFreeMemory(v.dev, m.mem, nullptr);
		for (Impl::Frame &f : v.frames) {
			for (auto &t : f.trash) t();
			for (auto &s : f.staging) v.freeBuffer(s);
			v.freeBuffer(f.verts);
			if (f.fence) vkDestroyFence(v.dev, f.fence, nullptr);
			if (f.acquired) vkDestroySemaphore(v.dev, f.acquired, nullptr);
			if (f.pool) vkDestroyCommandPool(v.dev, f.pool, nullptr);
		}
		v.freeBuffer(v.indices);
		v.destroySwapchain();
		for (VkPipeline p : { v.spriteWorld, v.spriteCut, v.fxWorld, v.spriteUi, v.easu, v.smooth, v.blur, v.final_, v.finalCanvas, v.present })
			if (p) vkDestroyPipeline(v.dev, p, nullptr);
		for (VkRenderPass p : { v.passTarget, v.passSwap })
			if (p) vkDestroyRenderPass(v.dev, p, nullptr);
		for (VkDescriptorPool p : v.pools) vkDestroyDescriptorPool(v.dev, p, nullptr);
		if (v.layout) vkDestroyPipelineLayout(v.dev, v.layout, nullptr);
		if (v.setLayout) vkDestroyDescriptorSetLayout(v.dev, v.setLayout, nullptr);
		if (v.nearest) vkDestroySampler(v.dev, v.nearest, nullptr);
		if (v.linear) vkDestroySampler(v.dev, v.linear, nullptr);
		vkDestroyDevice(v.dev, nullptr);
	}
	if (v.surface) vkDestroySurfaceKHR(v.instance, v.surface, nullptr);
	if (v.instance) vkDestroyInstance(v.instance, nullptr);
	d.reset();
}

void Renderer::suspend()
{
	if (!d || !d->window || !d->surface) return;
	vkDeviceWaitIdle(d->dev);
	d->destroySwapchain();
	vkDestroySurfaceKHR(d->instance, d->surface, nullptr);
	d->surface = VK_NULL_HANDLE;
}

bool Renderer::resume(SDL_Window *window)
{
	if (!d) return false;
	if (d->surface) return true;
	d->window = window;
	if (!d->createSurface()) return false;
	d->dirty = true;
	return true;
}

void Renderer::resized()
{
	if (d) d->dirty = true;
}

void Renderer::setVsync(bool on)
{
	if (d->vsync == on) return;
	d->vsync = on;
	d->dirty = true;
}

// ---------------------------------------------------------------- texturas

TexId Renderer::texture(int w, int h, Format f, const void *pixels, bool linear, bool lasting)
{
	static const VkFormat vf[] = { VK_FORMAT_R8_UNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8B8A8_UNORM };
	static const int bpp[] = { 1, 2, 4 };
	Impl &v = *d;
	int max = int(v.props.limits.maxImageDimension2D);
	if (w <= 0 || h <= 0 || w > max || h > max) return 0;
	Impl::Tex t;
	t.w = w, t.h = h, t.format = f, t.lasting = lasting, t.live = true;
	if (!v.makeImage(t.image, vf[f], w, h, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) return 0;
	VkMemoryRequirements q;
	vkGetImageMemoryRequirements(v.dev, t.image, &q);
	u32 type = v.memoryType(q.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VkMemoryAllocateInfo ai { VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
	ai.memoryTypeIndex = type;
	if (lasting) {
		ai.allocationSize = q.size;
		if (vkAllocateMemory(v.dev, &ai, nullptr, &t.own) != VK_SUCCESS) return vkDestroyImage(v.dev, t.image, nullptr), 0;
		vkBindImageMemory(v.dev, t.image, t.own, 0);
	} else {
		// As da partida dividem blocos grandes, soltos de uma vez no fim.
		Impl::Memory *m = nullptr;
		VkDeviceSize at = 0;
		for (auto &b : v.matchMem) {
			at = (b.used + q.alignment - 1) / q.alignment * q.alignment;
			if (b.type == type && at + q.size <= b.size) {
				m = &b;
				break;
			}
		}
		if (!m) {
			Impl::Memory b;
			b.type = type;
			b.size = std::max<VkDeviceSize>(32 << 20, q.size);
			ai.allocationSize = b.size;
			if (vkAllocateMemory(v.dev, &ai, nullptr, &b.mem) != VK_SUCCESS) return vkDestroyImage(v.dev, t.image, nullptr), 0;
			v.matchMem.push_back(b);
			m = &v.matchMem.back();
			at = 0;
		}
		vkBindImageMemory(v.dev, t.image, m->mem, at);
		m->used = at + q.size;
	}
	t.view = v.makeView(t.image, vf[f]);
	t.set = v.makeSet(t.view, linear ? v.linear : v.nearest);
	v.copyIn(t, 0, 0, w, h, pixels, true);
	bytes_ += size_t(w) * size_t(h) * size_t(bpp[f]);
	int id;
	if (!v.freeTex.empty()) id = v.freeTex.back(), v.freeTex.pop_back(), v.tex[size_t(id)] = t;
	else id = int(v.tex.size()), v.tex.push_back(t);
	return id;
}

void Renderer::update(TexId id, int x, int y, int w, int h, const void *pixels)
{
	if (id < 0 || size_t(id) >= d->tex.size() || !d->tex[size_t(id)].live) return;
	d->copyIn(d->tex[size_t(id)], x, y, w, h, pixels, false);
}

void Renderer::release(TexId id)
{
	if (id <= 0 || size_t(id) >= d->tex.size() || !d->tex[size_t(id)].live) return;
	static const int bpp[] = { 1, 2, 4 };
	Impl::Tex t = d->tex[size_t(id)];
	d->tex[size_t(id)].live = false;
	bytes_ -= size_t(t.w) * size_t(t.h) * size_t(bpp[t.format]);
	Impl *v = d.get();
	v->later([v, t, id] {
		v->freeSet(t.set);
		vkDestroyImageView(v->dev, t.view, nullptr);
		vkDestroyImage(v->dev, t.image, nullptr);
		if (t.own) vkFreeMemory(v->dev, t.own, nullptr);
		v->freeTex.push_back(id);
	});
}

void Renderer::releaseMatch()
{
	Impl &v = *d;
	if (!v.active) v.flushUploads();
	vkDeviceWaitIdle(v.dev);
	for (size_t i = 0; i < v.tex.size(); i++)
		if (v.tex[i].live && !v.tex[i].lasting) release(TexId(i));
	for (auto &f : v.frames) {
		for (auto &t : f.trash) t();
		f.trash.clear();
	}
	for (auto &m : v.matchMem) vkFreeMemory(v.dev, m.mem, nullptr);
	v.matchMem.clear();
}

int Renderer::paletteRow(const u32 rgba[256])
{
	u64 key = 1469598103934665603ull;
	for (int i = 0; i < 256; i++) key = (key ^ rgba[i]) * 1099511628211ull;
	auto it = d->rowCache.find(key);
	if (it != d->rowCache.end()) return it->second;
	int row = nextRow_ < kPaletteRows ? nextRow_++ : 0;
	update(d->palette, 0, row, 256, 1, rgba);
	d->rowCache[key] = row;
	return row;
}

// ---------------------------------------------------------------- quadro

bool Renderer::begin()
{
	Impl &v = *d;
	if (v.window) {
		if (!v.surface) return false;
		if (v.dirty || !v.swap) {
			if (!v.createSwapchain()) return false;
			if (!v.createPipelines(v.passSwap)) return false;
		}
	}
	Impl::Frame &f = v.frames[v.frame];
	if (v.window) {
		VkResult a = vkAcquireNextImageKHR(v.dev, v.swap, 1000000000ull, f.acquired, VK_NULL_HANDLE, &v.imageIndex);
		if (a == VK_ERROR_SURFACE_LOST_KHR) { // a janela trocou (celular): refaz a superfície
			SDL_Window *w = v.window;
			suspend();
			resume(w);
			return false;
		}
		if (a == VK_ERROR_OUT_OF_DATE_KHR) {
			v.dirty = true;
			return false;
		}
		if (a != VK_SUCCESS && a != VK_SUBOPTIMAL_KHR) return false;
	}
	f.vertAt = 0;
	drawCalls = quads = 0;
	VkCommandBufferBeginInfo bi { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(f.draw, &bi);
	v.worldDrawn = false;
	v.pass = Impl::None;
	v.active = true;
	verts_.clear(), batches_.clear();
	noClip();
	return true;
}

void Renderer::beginWorld(float x, float y, int w, int h, int mapW, int mapH, float time, TexId ground, const VideoOptions &o)
{
	Impl &v = *d;
	v.opt = o;
	// O alvo tem um pixel a mais em cada eixo; a fração da câmera entra só na ampliação, e a arte
	// continua alinhada à própria grade.
	v.viewX = std::floor(x), v.viewY = std::floor(y);
	v.fracX = x - v.viewX, v.fracY = y - v.viewY;
	v.viewW = std::max(16, w) + 1, v.viewH = std::max(16, h) + 1;
	v.mapW = mapW, v.mapH = mapH, v.time = time, v.groundTex = ground;
	v.pass = Impl::World;
}

/// Os sprites de alta resolução, os efeitos e tudo o que é desenhado por cima deles, na mesma ordem.
bool Renderer::gatherDetail(std::vector<Vertex> &verts, std::vector<Batch> &batches) const
{
	constexpr float cell = 32;
	const int gw = int(float(d->viewW) / cell) + 1, gh = int(float(d->viewH) / cell) + 1;
	std::vector<u8> used;
	for (const Batch &b : batches_)
		for (u32 q = b.first; q < b.first + b.count; q++) {
			const Vertex *v = &verts_[size_t(q) * 4];
			const bool hd = b.fx || (v->mode & 255) == u32(kDetail);
			if (!hd && used.empty()) continue;
			float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
			for (int i = 0; i < 4; i++) x0 = std::min(x0, v[i].x), x1 = std::max(x1, v[i].x), y0 = std::min(y0, v[i].y), y1 = std::max(y1, v[i].y);
			const float l = x0 - d->viewX, t = y0 - d->viewY, r = x1 - d->viewX, e = y1 - d->viewY;
			if (r < 0 || e < 0 || l > float(d->viewW) || t > float(d->viewH)) continue;
			const int cx0 = std::clamp(int(l / cell), 0, gw - 1), cx1 = std::clamp(int(r / cell), 0, gw - 1), cy0 = std::clamp(int(t / cell), 0, gh - 1), cy1 = std::clamp(int(e / cell), 0, gh - 1);
			bool take = hd;
			if (hd && used.empty()) used.assign(size_t(gw * gh), 0);
			for (int y = cy0; y <= cy1; y++)
				for (int x = cx0; x <= cx1; x++) {
					u8 &m = used[size_t(y * gw + x)];
					if (hd) m = 1;
					else take |= m != 0;
				}
			if (!take || verts.size() / 4 >= kUiQuads / 2) continue;
			if (batches.empty() || batches.back().tex != b.tex || batches.back().cut == hd || batches.back().fx != b.fx) {
				Batch n { b.tex, u32(verts.size() / 4), 0, {}, !hd, b.fx };
				memcpy(n.clip, b.clip, sizeof n.clip);
				batches.push_back(n);
			}
			batches.back().count++;
			verts.insert(verts.end(), v, v + 4);
		}
	return !verts.empty();
}

void Renderer::flush(Layer layer)
{
	const bool world = layer != kUi;
	Impl &v = *d;
	Impl::Frame &f = v.frames[v.frame];
	VkCommandBuffer cb = f.draw;
	size_t bytes = verts_.size() * sizeof(Vertex);
	if (f.vertAt + bytes > f.verts.size) {
		verts_.clear(), batches_.clear();
		return;
	}
	if (bytes) memcpy(static_cast<u8 *>(f.verts.map) + f.vertAt, verts_.data(), bytes);
	vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, world ? v.spriteWorld : v.spriteUi);
	PushData p {};
	float w = float(world ? v.viewW : width_), h = float(world ? v.viewH : height_), ox = v.viewX, oy = v.viewY;
	int sw = world ? v.viewW : width_, sh = world ? v.viewH : height_;
	if (layer == kDetailLayer) { // direto na grade da tela, com a fração da câmera
		w -= 1, h -= 1, ox += v.fracX, oy += v.fracY;
		sw = v.detail.w, sh = v.detail.h;
		p.v[8] = 1;
	}
	p.v[0] = 2 / w, p.v[1] = 2 / h;
	p.v[2] = -1 - (world ? ox * 2 / w : 0), p.v[3] = -1 - (world ? oy * 2 / h : 0);
	p.v[4] = v.time, p.v[5] = float(v.mapW), p.v[6] = float(v.mapH), p.v[7] = v.opt.water && world ? 1.f : 0.f;
	v.push(cb, p);
	v.bind(cb, 1, v.tex[size_t(v.palette)].set);
	v.bind(cb, 2, v.tex[size_t(v.groundTex)].set);
	vkCmdBindIndexBuffer(cb, v.indices.buf, 0, VK_INDEX_TYPE_UINT16);
	int last = -1;
	VkPipeline bound = world ? v.spriteWorld : v.spriteUi;
	for (const Batch &b : batches_) {
		if (b.fx && (!world || (layer == kWorld && v.fxAbove))) continue;
		if (VkPipeline want = b.fx ? v.fxWorld : b.cut ? v.spriteCut : world ? v.spriteWorld : v.spriteUi; want != bound) vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, bound = want);
		if (b.tex != last) v.bind(cb, 0, v.tex[size_t(v.tex[size_t(b.tex)].live ? b.tex : 0)].set);
		last = b.tex;
		int x0 = std::clamp(b.clip[0], 0, sw), y0 = std::clamp(b.clip[1], 0, sh), x1 = std::clamp(b.clip[2], x0, sw), y1 = std::clamp(b.clip[3], y0, sh);
		VkRect2D sc { { x0, y0 }, { u32(x1 - x0), u32(y1 - y0) } };
		vkCmdSetScissor(cb, 0, 1, &sc);
		for (u32 at = 0; at < b.count; at += 16384) {
			VkDeviceSize off = f.vertAt + VkDeviceSize(b.first + at) * 4 * sizeof(Vertex);
			vkCmdBindVertexBuffers(cb, 0, 1, &f.verts.buf, &off);
			vkCmdDrawIndexed(cb, std::min(16384u, b.count - at) * 6, 1, 0, 0, 0);
			drawCalls++;
		}
	}
	quads += int(verts_.size() / 4);
	f.vertAt += bytes;
	verts_.clear(), batches_.clear();
}

void Renderer::beginUi()
{
	Impl &v = *d;
	VkCommandBuffer cb = v.frames[v.frame].draw;
	bool world = v.pass == Impl::World;
	VkDescriptorSet blank = v.tex[0].set, src = blank, glow = blank;
	const VideoOptions &o = v.opt;
	PushData fin {};
	int outW = width_, outH = height_;
	if (world) {
		noClip();
		// A vista tem mais arte do que a tela tem pixels: pronta em 1:1 e só então reduzida.
		if (v.viewW - 1 > width_) outW = v.viewW - 1, outH = v.viewH - 1;
		else if (v.canvas.image) v.freeTarget(v.canvas);
		if (!v.makeTarget(v.world, v.viewW, v.viewH) || (outW != width_ && !v.makeTarget(v.canvas, outW, outH))) {
			logf("video: a vista de %dx%d nao cabe na placa", v.viewW, v.viewH);
			v.freeTarget(v.world), v.freeTarget(v.canvas);
			maxView_ = std::max(1024, std::max(v.viewW, v.viewH) * 3 / 4); // vale a partir do próximo quadro
			verts_.clear(), batches_.clear();
			world = false, outW = width_, outH = height_;
		}
	}
	bool detail = false;
	if (world) {
		std::vector<Vertex> above;
		std::vector<Batch> aboveBatches;
		if (outW * 5 >= v.viewW * 6) detail = gatherDetail(above, aboveBatches) && v.makeTarget(v.detail, outW, outH);
		v.fxAbove = detail;
		v.beginPass(cb, v.passTarget, v.world.fb, v.viewW, v.viewH);
		flush(kWorld);
		vkCmdEndRenderPass(cb);
		if (detail) {
			verts_ = std::move(above), batches_ = std::move(aboveBatches);
			v.beginPass(cb, v.passTarget, v.detail.fb, outW, outH, 0);
			flush(kDetailLayer);
			vkCmdEndRenderPass(cb);
		}
		Impl::Target *cur = &v.world;
		if (o.smooth && v.viewW * 2 <= int(v.props.limits.maxImageDimension2D) && float(outW) / float(v.viewW) >= 1.4f) {
			v.makeTarget(v.smoothed, v.viewW * 2, v.viewH * 2);
			v.beginPass(cb, v.passTarget, v.smoothed.fb, v.smoothed.w, v.smoothed.h);
			PushData p {};
			p.v[0] = float(cur->w), p.v[1] = float(cur->h), p.v[4] = float(v.smoothed.w), p.v[5] = float(v.smoothed.h);
			v.screenQuad(cb, v.smooth, cur->nearest, blank, p);
			vkCmdEndRenderPass(cb);
			cur = &v.smoothed;
		}
		if (o.glow > 0) {
			int gw = std::max(8, v.viewW / 3), gh = std::max(8, v.viewH / 3);
			v.makeTarget(v.glowA, gw, gh);
			v.makeTarget(v.glowB, gw, gh);
			PushData p {};
			p.v[0] = float(v.world.w), p.v[1] = float(v.world.h), p.v[4] = 2.2f, p.v[5] = 0, p.v[6] = 1;
			v.beginPass(cb, v.passTarget, v.glowA.fb, gw, gh);
			v.screenQuad(cb, v.blur, v.world.linear, blank, p);
			vkCmdEndRenderPass(cb);
			p.v[0] = float(gw), p.v[1] = float(gh), p.v[4] = 0, p.v[5] = 1.4f, p.v[6] = 0;
			v.beginPass(cb, v.passTarget, v.glowB.fb, gw, gh);
			v.screenQuad(cb, v.blur, v.glowA.linear, blank, p);
			vkCmdEndRenderPass(cb);
			glow = v.glowB.linear;
		}
		int kind = 0;
		if (o.upscale == Upscale::Fsr && outW >= v.viewW) {
			v.makeTarget(v.upscaled, outW, outH);
			PushData p {};
			float k = float(cur->w) / float(v.viewW);
			p.v[0] = float(cur->w), p.v[1] = float(cur->h), p.v[2] = float(cur->w) - k, p.v[3] = float(cur->h) - k;
			p.v[4] = float(outW), p.v[5] = float(outH), p.v[6] = v.fracX * k, p.v[7] = v.fracY * k;
			v.beginPass(cb, v.passTarget, v.upscaled.fb, outW, outH);
			v.screenQuad(cb, v.easu, cur->linear, blank, p);
			vkCmdEndRenderPass(cb);
			cur = &v.upscaled;
		} else kind = o.upscale == Upscale::Nearest ? 1 : o.upscale == Upscale::Sharp ? 2 : 3;
		src = kind == 1 ? cur->nearest : cur->linear;
		float f[20] = { float(cur->w), float(cur->h), float(kind + (detail ? 8 : 0)), o.sharpness, float(outW), float(outH), o.glow, v.time,
			o.vibrance, o.contrast, o.gamma, o.brightness, o.crt, o.vignette, o.deband, o.warmth,
			v.fracX / float(v.viewW), v.fracY / float(v.viewH), float(v.viewW - 1) / float(v.viewW), float(v.viewH - 1) / float(v.viewH) };
		memcpy(fin.v, f, sizeof f);
	}
	const bool other = outW != width_;
	if (other) {
		v.beginPass(cb, v.passTarget, v.canvas.fb, outW, outH);
		v.screenQuad(cb, v.finalCanvas, src, glow, fin, detail ? v.detail.nearest : blank);
		vkCmdEndRenderPass(cb);
	}
	v.beginPass(cb, v.screenPass(), v.screenFb(), width_, height_);
	if (other) {
		PushData p {};
		p.v[0] = float(outW), p.v[1] = float(outH), p.v[4] = float(width_), p.v[5] = float(height_);
		v.screenQuad(cb, v.present, v.canvas.linear, blank, p);
	} else if (world) v.screenQuad(cb, v.final_, src, glow, fin, detail ? v.detail.nearest : blank);
	v.pass = Impl::Ui;
}

void Renderer::end()
{
	Impl &v = *d;
	Impl::Frame &f = v.frames[v.frame];
	if (v.pass != Impl::Ui) beginUi();
	flush(kUi);
	vkCmdEndRenderPass(f.draw);
	Impl::Buffer shot;
	const bool grab = capture_ && (!v.window || v.canCapture);
	if (grab) {
		v.makeBuffer(shot, VkDeviceSize(width_) * VkDeviceSize(height_) * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
		VkImageLayout now = v.window ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		v.barrier(f.draw, v.screenImage(), now, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
		VkBufferImageCopy c {};
		c.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
		c.imageExtent = { u32(width_), u32(height_), 1 };
		vkCmdCopyImageToBuffer(f.draw, v.screenImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot.buf, 1, &c);
		v.barrier(f.draw, v.screenImage(), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, now, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
	}
	vkEndCommandBuffer(f.draw);
	vkEndCommandBuffer(f.upload);
	vkResetFences(v.dev, 1, &f.fence);
	VkCommandBuffer cbs[2] = { f.upload, f.draw };
	VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkSubmitInfo si { VK_STRUCTURE_TYPE_SUBMIT_INFO };
	si.commandBufferCount = 2;
	si.pCommandBuffers = cbs;
	if (v.window) {
		si.waitSemaphoreCount = 1, si.pWaitSemaphores = &f.acquired, si.pWaitDstStageMask = &wait;
		si.signalSemaphoreCount = 1, si.pSignalSemaphores = &v.rendered[v.imageIndex];
	}
	vkQueueSubmit(v.queue, 1, &si, f.fence);
	if (v.window) {
		VkPresentInfoKHR pi { VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		pi.waitSemaphoreCount = 1, pi.pWaitSemaphores = &v.rendered[v.imageIndex];
		pi.swapchainCount = 1, pi.pSwapchains = &v.swap, pi.pImageIndices = &v.imageIndex;
		VkResult p = vkQueuePresentKHR(v.queue, &pi);
		// SUBOPTIMAL é o estado normal no Android com a tela girada; só recria se o tamanho mudou.
		if (p == VK_ERROR_OUT_OF_DATE_KHR || p == VK_ERROR_SURFACE_LOST_KHR) v.dirty = true;
		else if (p == VK_SUBOPTIMAL_KHR) {
			VkSurfaceCapabilitiesKHR cap;
			if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(v.phys, v.surface, &cap) == VK_SUCCESS && cap.currentExtent.width != 0xFFFFFFFF && (int(cap.currentExtent.width) != width_ || int(cap.currentExtent.height) != height_)) v.dirty = true;
		}
	}
	if (capture_) {
		auto done = std::move(capture_);
		capture_ = nullptr;
		if (grab) {
			vkWaitForFences(v.dev, 1, &f.fence, VK_TRUE, UINT64_MAX);
			Bytes px(size_t(width_) * size_t(height_) * 4);
			memcpy(px.data(), shot.map, px.size());
			if (v.window && v.swapFormat == VK_FORMAT_B8G8R8A8_UNORM)
				for (size_t i = 0; i < px.size(); i += 4) std::swap(px[i], px[i + 2]);
			for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
			v.freeBuffer(shot);
			done(px, width_, height_);
		}
	}
	// Passa ao próximo conjunto: espera a placa terminar com ele e recicla o que ele usava.
	v.frame = (v.frame + 1) % kFrames;
	Impl::Frame &n = v.frames[v.frame];
	vkWaitForFences(v.dev, 1, &n.fence, VK_TRUE, UINT64_MAX);
	vkResetCommandPool(v.dev, n.pool, 0);
	for (auto &s : n.staging) v.freeBuffer(s);
	n.staging.clear();
	auto trash = std::move(n.trash);
	n.trash.clear();
	for (auto &t : trash) t();
	v.beginUploads();
	v.active = false;
	v.pass = Impl::None;
}

// ---------------------------------------------------------------- desenho

void Renderer::push(TexId t, const Vertex q[4])
{
	if (verts_.size() / 4 >= (d->pass == Impl::World ? kMaxQuads - kUiQuads : kMaxQuads - 4)) return;
	const bool fx = (q->mode & 255) >= kBurst;
	if (batches_.empty() || batches_.back().tex != t || batches_.back().fx != fx || memcmp(batches_.back().clip, clip_, sizeof clip_)) {
		Batch b { t, u32(verts_.size() / 4), 0, {}, false, fx };
		memcpy(b.clip, clip_, sizeof clip_);
		batches_.push_back(b);
	}
	batches_.back().count++;
	verts_.insert(verts_.end(), q, q + 4);
}

void Renderer::quad(TexId t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, Color c, int mode, int param)
{
	u32 m = u32(mode) | u32(param) << 8;
	Vertex q[4] = { { x, y, u0, v0, c, m }, { x + w, y, u1, v0, c, m }, { x, y + h, u0, v1, c, m }, { x + w, y + h, u1, v1, c, m } };
	push(t, q);
}

void Renderer::rect(float x, float y, float w, float h, Color c) { quad(batches_.empty() ? 0 : batches_.back().tex, x, y, w, h, 0, 0, 0, 0, c, 0); }

void Renderer::gradient(float x, float y, float w, float h, Color a, Color b)
{
	Vertex q[4] = { { x, y, 0, 0, a, 0 }, { x + w, y, 0, 0, a, 0 }, { x, y + h, 0, 0, b, 0 }, { x + w, y + h, 0, 0, b, 0 } };
	push(batches_.empty() ? 0 : batches_.back().tex, q);
}

void Renderer::image(TexId t, float x, float y, float w, float h, Color c, float u0, float v0, float u1, float v1) { quad(t, x, y, w, h, u0, v0, u1, v1, c, 1); }

void Renderer::line(float x0, float y0, float x1, float y1, float thick, Color c)
{
	float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
	if (l < 0.01f) return;
	float nx = -dy / l * thick / 2, ny = dx / l * thick / 2;
	Vertex q[4] = { { x0 + nx, y0 + ny, 0, 0, c, 0 }, { x1 + nx, y1 + ny, 0, 0, c, 0 }, { x0 - nx, y0 - ny, 0, 0, c, 0 }, { x1 - nx, y1 - ny, 0, 0, c, 0 } };
	push(batches_.empty() ? 0 : batches_.back().tex, q);
}

void Renderer::ring(float cx, float cy, float rx, float ry, float thick, Color c)
{
	quad(batches_.empty() ? 0 : batches_.back().tex, cx - rx, cy - ry, rx * 2, ry * 2, -1, -1, 1, 1, c, 6, std::clamp(int(thick / std::max(1.f, rx) * 100), 1, 100));
}
void Renderer::disc(float cx, float cy, float rx, float ry, Color c) { quad(batches_.empty() ? 0 : batches_.back().tex, cx - rx, cy - ry, rx * 2, ry * 2, -1, -1, 1, 1, c, 9); }
void Renderer::glow(float cx, float cy, float rx, float ry, Color c) { quad(batches_.empty() ? 0 : batches_.back().tex, cx - rx, cy - ry, rx * 2, ry * 2, -1, -1, 1, 1, c, 7); }

void Renderer::fx(FxKind kind, float cx, float cy, float ax, float ay, float bx, float by, Color c, int seed, float more)
{
	const int high = kind == kBolt ? std::clamp(int(more * 8), 8, 4095) : std::clamp(int(more * 4095), 0, 4095);
	const u32 m = u32(kind) | u32(seed & 4095) << 8 | u32(high) << 20;
	Vertex q[4] = { { cx - ax - bx, cy - ay - by, -1, -1, c, m }, { cx + ax - bx, cy + ay - by, 1, -1, c, m }, { cx - ax + bx, cy - ay + by, -1, 1, c, m }, { cx + ax + bx, cy + ay + by, 1, 1, c, m } };
	push(batches_.empty() ? 0 : batches_.back().tex, q);
}

void Renderer::clip(float x, float y, float w, float h)
{
	clip_[0] = int(x), clip_[1] = int(y), clip_[2] = int(x + w), clip_[3] = int(y + h);
}
void Renderer::noClip() { clip_[0] = clip_[1] = 0, clip_[2] = clip_[3] = 1 << 20; }
