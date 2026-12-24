#include "android_debug_log.h"

#if !defined(SILK_DEBUG) || !SILK_DEBUG
#error "android_debug_log.c must only be compiled by the Debug build."
#endif

#include <android/log.h>
#include <jni.h>
#include <vulkan/vulkan.h>

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#define SILK_ANDROID_LOG_TAG "SilkNative"
#define SILK_ANDROID_DEBUG_LOG_PATH "/storage/emulated/0/debug.log"

static int silk_android_debug_clear_exception(JNIEnv *env, const char *operation)
{
	if (!(*env)->ExceptionCheck(env))
	{
		return 0;
	}

	(*env)->ExceptionClear(env);
	__android_log_print(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "JNI operation failed: %s.", operation);
	return 1;
}

static int silk_android_debug_get_env(ANativeActivity *activity, JNIEnv **env, int *attached)
{
	jint result;

	*env = NULL;
	*attached = 0;
	if (activity == NULL || activity->vm == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "NativeActivity JavaVM is unavailable.");
		return 0;
	}

	result = (*activity->vm)->GetEnv(activity->vm, (void **)env, JNI_VERSION_1_6);
	if (result == JNI_OK)
	{
		return 1;
	}
	if (result != JNI_EDETACHED)
	{
		__android_log_print(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "JavaVM.GetEnv failed: %d.", result);
		return 0;
	}

	result = (*activity->vm)->AttachCurrentThread(activity->vm, env, NULL);
	if (result != JNI_OK)
	{
		__android_log_print(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "JavaVM.AttachCurrentThread failed: %d.", result);
		*env = NULL;
		return 0;
	}

	*attached = 1;
	return 1;
}

static void silk_android_debug_release_env(ANativeActivity *activity, int attached)
{
	if (attached && activity != NULL && activity->vm != NULL)
	{
		(*activity->vm)->DetachCurrentThread(activity->vm);
	}
}

static int silk_android_debug_has_storage_access(JNIEnv *env)
{
	jclass environment_class;
	jmethodID method;
	jboolean granted;

	environment_class = (*env)->FindClass(env, "android/os/Environment");
	if (silk_android_debug_clear_exception(env, "Environment class lookup") || environment_class == NULL)
	{
		return -1;
	}

	method = (*env)->GetStaticMethodID(env, environment_class, "isExternalStorageManager", "()Z");
	if (silk_android_debug_clear_exception(env, "isExternalStorageManager lookup") || method == NULL)
	{
		(*env)->DeleteLocalRef(env, environment_class);
		return -1;
	}

	granted = (*env)->CallStaticBooleanMethod(env, environment_class, method);
	if (silk_android_debug_clear_exception(env, "isExternalStorageManager call"))
	{
		(*env)->DeleteLocalRef(env, environment_class);
		return -1;
	}

	(*env)->DeleteLocalRef(env, environment_class);
	return granted == JNI_TRUE;
}

static int silk_android_debug_open_storage_settings(JNIEnv *env, jobject activity_object)
{
	jclass activity_class = NULL;
	jclass uri_class = NULL;
	jclass intent_class = NULL;
	jmethodID get_package_method;
	jmethodID start_activity_method;
	jmethodID parse_method;
	jmethodID intent_constructor;
	jstring package_name = NULL;
	jstring action = NULL;
	jstring uri_text = NULL;
	const char *package_utf = NULL;
	char package_uri[512];
	jobject uri = NULL;
	jobject intent = NULL;
	int success = 0;
	int written;

	if (activity_object == NULL)
	{
		return 0;
	}

	activity_class = (*env)->GetObjectClass(env, activity_object);
	if (silk_android_debug_clear_exception(env, "NativeActivity class lookup") || activity_class == NULL)
	{
		goto cleanup;
	}

	get_package_method = (*env)->GetMethodID(env, activity_class, "getPackageName", "()Ljava/lang/String;");
	if (silk_android_debug_clear_exception(env, "NativeActivity.getPackageName lookup") || get_package_method == NULL)
	{
		goto cleanup;
	}

	start_activity_method = (*env)->GetMethodID(env, activity_class, "startActivity", "(Landroid/content/Intent;)V");
	if (silk_android_debug_clear_exception(env, "NativeActivity.startActivity lookup") || start_activity_method == NULL)
	{
		goto cleanup;
	}

	package_name = (jstring)(*env)->CallObjectMethod(env, activity_object, get_package_method);
	if (silk_android_debug_clear_exception(env, "NativeActivity.getPackageName") || package_name == NULL)
	{
		goto cleanup;
	}

	package_utf = (*env)->GetStringUTFChars(env, package_name, NULL);
	if (silk_android_debug_clear_exception(env, "GetStringUTFChars(package name)") || package_utf == NULL)
	{
		goto cleanup;
	}

	written = snprintf(package_uri, sizeof(package_uri), "package:%s", package_utf);
	(*env)->ReleaseStringUTFChars(env, package_name, package_utf);
	package_utf = NULL;
	if (written < 0 || (size_t)written >= sizeof(package_uri))
	{
		goto cleanup;
	}

	uri_class = (*env)->FindClass(env, "android/net/Uri");
	if (silk_android_debug_clear_exception(env, "Uri class lookup") || uri_class == NULL)
	{
		goto cleanup;
	}

	parse_method = (*env)->GetStaticMethodID(env, uri_class, "parse", "(Ljava/lang/String;)Landroid/net/Uri;");
	if (silk_android_debug_clear_exception(env, "Uri.parse lookup") || parse_method == NULL)
	{
		goto cleanup;
	}

	uri_text = (*env)->NewStringUTF(env, package_uri);
	if (silk_android_debug_clear_exception(env, "NewStringUTF(package URI)") || uri_text == NULL)
	{
		goto cleanup;
	}

	uri = (*env)->CallStaticObjectMethod(env, uri_class, parse_method, uri_text);
	if (silk_android_debug_clear_exception(env, "Uri.parse call") || uri == NULL)
	{
		goto cleanup;
	}

	intent_class = (*env)->FindClass(env, "android/content/Intent");
	if (silk_android_debug_clear_exception(env, "Intent class lookup") || intent_class == NULL)
	{
		goto cleanup;
	}

	intent_constructor = (*env)->GetMethodID(
		env,
		intent_class,
		"<init>",
		"(Ljava/lang/String;Landroid/net/Uri;)V");
	if (silk_android_debug_clear_exception(env, "Intent constructor lookup") || intent_constructor == NULL)
	{
		goto cleanup;
	}

	action = (*env)->NewStringUTF(env, "android.settings.MANAGE_APP_ALL_FILES_ACCESS_PERMISSION");
	if (silk_android_debug_clear_exception(env, "NewStringUTF(settings action)") || action == NULL)
	{
		goto cleanup;
	}

	intent = (*env)->NewObject(env, intent_class, intent_constructor, action, uri);
	if (silk_android_debug_clear_exception(env, "Intent construction") || intent == NULL)
	{
		goto cleanup;
	}

	(*env)->CallVoidMethod(env, activity_object, start_activity_method, intent);
	if (silk_android_debug_clear_exception(env, "NativeActivity.startActivity"))
	{
		goto cleanup;
	}

	success = 1;

cleanup:
	if (package_utf != NULL && package_name != NULL)
	{
		(*env)->ReleaseStringUTFChars(env, package_name, package_utf);
	}
	if (intent != NULL) (*env)->DeleteLocalRef(env, intent);
	if (action != NULL) (*env)->DeleteLocalRef(env, action);
	if (uri != NULL) (*env)->DeleteLocalRef(env, uri);
	if (uri_text != NULL) (*env)->DeleteLocalRef(env, uri_text);
	if (package_name != NULL) (*env)->DeleteLocalRef(env, package_name);
	if (intent_class != NULL) (*env)->DeleteLocalRef(env, intent_class);
	if (uri_class != NULL) (*env)->DeleteLocalRef(env, uri_class);
	if (activity_class != NULL) (*env)->DeleteLocalRef(env, activity_class);
	return success;
}

void silk_android_debug_log_request_storage_permission(ANativeActivity *activity)
{
	JNIEnv *env;
	int attached;
	int access;

	if (!silk_android_debug_get_env(activity, &env, &attached))
	{
		return;
	}

	access = silk_android_debug_has_storage_access(env);
	if (access == 1)
	{
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "All-files access is already granted.");
	}
	else if (access == 0)
	{
		__android_log_write(
			ANDROID_LOG_WARN,
			SILK_ANDROID_LOG_TAG,
			"Enable 'Allow access to manage all files' in Settings to write /storage/emulated/0/debug.log.");

		if (!silk_android_debug_open_storage_settings(env, activity->clazz))
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_LOG_TAG,
				"Could not open the app-specific all-files access settings page.");
		}
	}
	else
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Could not determine all-files access; debug.log will not be written.");
	}

	silk_android_debug_release_env(activity, attached);
}

static void silk_android_debug_write_build_string(
	JNIEnv *env,
	FILE *file,
	jclass build_class,
	const char *field_name)
{
	jfieldID field;
	jstring value;
	const char *utf;

	field = (*env)->GetStaticFieldID(env, build_class, field_name, "Ljava/lang/String;");
	if (silk_android_debug_clear_exception(env, field_name) || field == NULL)
	{
		fprintf(file, "Build.%s=unavailable\n", field_name);
		return;
	}

	value = (jstring)(*env)->GetStaticObjectField(env, build_class, field);
	if (silk_android_debug_clear_exception(env, field_name) || value == NULL)
	{
		fprintf(file, "Build.%s=unavailable\n", field_name);
		return;
	}

	utf = (*env)->GetStringUTFChars(env, value, NULL);
	if (!silk_android_debug_clear_exception(env, "GetStringUTFChars(Build field)") && utf != NULL)
	{
		fprintf(file, "Build.%s=%s\n", field_name, utf);
		(*env)->ReleaseStringUTFChars(env, value, utf);
	}
	else
	{
		fprintf(file, "Build.%s=unavailable\n", field_name);
	}

	(*env)->DeleteLocalRef(env, value);
}

static void silk_android_debug_write_android_info(JNIEnv *env, FILE *file)
{
	jclass build_class;
	jclass version_class;
	jfieldID sdk_field;
	jint sdk;

	build_class = (*env)->FindClass(env, "android/os/Build");
	if (silk_android_debug_clear_exception(env, "android.os.Build lookup") || build_class == NULL)
	{
		fprintf(file, "Android build properties=unavailable\n");
		return;
	}

	silk_android_debug_write_build_string(env, file, build_class, "MANUFACTURER");
	silk_android_debug_write_build_string(env, file, build_class, "MODEL");
	silk_android_debug_write_build_string(env, file, build_class, "DEVICE");
	silk_android_debug_write_build_string(env, file, build_class, "PRODUCT");
	silk_android_debug_write_build_string(env, file, build_class, "BOARD");
	silk_android_debug_write_build_string(env, file, build_class, "HARDWARE");
	(*env)->DeleteLocalRef(env, build_class);

	version_class = (*env)->FindClass(env, "android/os/Build$VERSION");
	if (silk_android_debug_clear_exception(env, "android.os.Build.VERSION lookup") || version_class == NULL)
	{
		fprintf(file, "Android version properties=unavailable\n");
		return;
	}

	silk_android_debug_write_build_string(env, file, version_class, "RELEASE");
	silk_android_debug_write_build_string(env, file, version_class, "SECURITY_PATCH");
	sdk_field = (*env)->GetStaticFieldID(env, version_class, "SDK_INT", "I");
	if (!silk_android_debug_clear_exception(env, "Build.VERSION.SDK_INT lookup") && sdk_field != NULL)
	{
		sdk = (*env)->GetStaticIntField(env, version_class, sdk_field);
		if (!silk_android_debug_clear_exception(env, "Build.VERSION.SDK_INT read"))
		{
			fprintf(file, "Android.SDK_INT=%d\n", sdk);
		}
	}
	else
	{
		fprintf(file, "Android.SDK_INT=unavailable\n");
	}

	(*env)->DeleteLocalRef(env, version_class);
}

static void silk_android_debug_write_cpu_info(FILE *file)
{
	static const char *const keys[] = {
		"processor",
		"Processor",
		"model name",
		"Hardware",
		"CPU implementer",
		"CPU architecture",
		"CPU variant",
		"CPU part",
		"CPU revision",
		"Features"
	};
	FILE *cpu_file;
	char line[2048];
	size_t key_index;
	unsigned int line_count = 0;

	cpu_file = fopen("/proc/cpuinfo", "r");
	if (cpu_file == NULL)
	{
		fprintf(file, "/proc/cpuinfo unavailable: errno=%d\n", errno);
		return;
	}

	while (fgets(line, sizeof(line), cpu_file) != NULL && line_count < 64)
	{
		for (key_index = 0; key_index < sizeof(keys) / sizeof(keys[0]); ++key_index)
		{
			size_t key_length = strlen(keys[key_index]);
			if (strncmp(line, keys[key_index], key_length) == 0 && line[key_length] == ':')
			{
				fputs(line, file);
				++line_count;
				break;
			}
		}
	}

	fclose(cpu_file);
	if (line_count == 0)
	{
		fprintf(file, "/proc/cpuinfo contains no recognized CPU fields.\n");
	}
}

static const char *silk_android_debug_vk_result_name(VkResult result)
{
	switch (result)
	{
	case VK_SUCCESS: return "VK_SUCCESS";
	case VK_INCOMPLETE: return "VK_INCOMPLETE";
	case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
	case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
	case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
	case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
	case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
	case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
	default: return "VK_RESULT_OTHER";
	}
}

static const char *silk_android_debug_vk_device_type(VkPhysicalDeviceType type)
{
	switch (type)
	{
	case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "integrated";
	case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return "discrete";
	case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return "virtual";
	case VK_PHYSICAL_DEVICE_TYPE_CPU: return "cpu";
	case VK_PHYSICAL_DEVICE_TYPE_OTHER: return "other";
	default: return "unknown";
	}
}

static int silk_android_debug_has_swapchain_extension(VkPhysicalDevice device)
{
	uint32_t count = 0;
	VkExtensionProperties *extensions;
	uint32_t index;
	int found = 0;

	if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, NULL) != VK_SUCCESS || count == 0)
	{
		return 0;
	}

	extensions = (VkExtensionProperties *)calloc(count, sizeof(*extensions));
	if (extensions == NULL)
	{
		return 0;
	}

	if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, extensions) == VK_SUCCESS)
	{
		for (index = 0; index < count; ++index)
		{
			if (strcmp(extensions[index].extensionName, "VK_KHR_swapchain") == 0)
			{
				found = 1;
				break;
			}
		}
	}

	free(extensions);
	return found;
}

static void silk_android_debug_write_gpu_info(FILE *file)
{
	PFN_vkEnumerateInstanceVersion enumerate_instance_version;
	uint32_t loader_version = VK_API_VERSION_1_0;
	VkApplicationInfo application_info;
	VkInstanceCreateInfo instance_info;
	VkInstance instance = VK_NULL_HANDLE;
	VkResult result;
	uint32_t device_count = 0;
	VkPhysicalDevice *devices = NULL;
	uint32_t device_index;

	fprintf(file, "\n[Vulkan]\nProbe=physical-device diagnostics only; no surface, swapchain or rendering.\n");
	enumerate_instance_version = (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(
		VK_NULL_HANDLE,
		"vkEnumerateInstanceVersion");
	if (enumerate_instance_version != NULL)
	{
		result = enumerate_instance_version(&loader_version);
		if (result != VK_SUCCESS)
		{
			fprintf(file, "Loader version query failed: %s (%d)\n", silk_android_debug_vk_result_name(result), result);
		}
	}

	fprintf(
		file,
		"Loader API version=%u.%u.%u\n",
		VK_API_VERSION_MAJOR(loader_version),
		VK_API_VERSION_MINOR(loader_version),
		VK_API_VERSION_PATCH(loader_version));

	memset(&application_info, 0, sizeof(application_info));
	application_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	application_info.pApplicationName = "Silk debug diagnostics";
	application_info.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
	application_info.pEngineName = "Silk";
	application_info.engineVersion = VK_MAKE_VERSION(0, 1, 0);
	application_info.apiVersion = VK_API_VERSION_1_0;

	memset(&instance_info, 0, sizeof(instance_info));
	instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	instance_info.pApplicationInfo = &application_info;

	result = vkCreateInstance(&instance_info, NULL, &instance);
	if (result != VK_SUCCESS)
	{
		fprintf(file, "vkCreateInstance failed: %s (%d)\n", silk_android_debug_vk_result_name(result), result);
		return;
	}

	result = vkEnumeratePhysicalDevices(instance, &device_count, NULL);
	if (result != VK_SUCCESS || device_count == 0)
	{
		fprintf(
			file,
			"vkEnumeratePhysicalDevices failed: %s (%d), physical devices=%" PRIu32 "\n",
			silk_android_debug_vk_result_name(result),
			result,
			device_count);
		vkDestroyInstance(instance, NULL);
		return;
	}

	devices = (VkPhysicalDevice *)calloc(device_count, sizeof(*devices));
	if (devices == NULL)
	{
		fprintf(file, "Physical-device list allocation failed for %" PRIu32 " entries.\n", device_count);
		vkDestroyInstance(instance, NULL);
		return;
	}

	result = vkEnumeratePhysicalDevices(instance, &device_count, devices);
	if (result != VK_SUCCESS && result != VK_INCOMPLETE)
	{
		fprintf(file, "Physical-device enumeration failed: %s (%d)\n", silk_android_debug_vk_result_name(result), result);
		free(devices);
		vkDestroyInstance(instance, NULL);
		return;
	}

	fprintf(file, "Physical device count=%" PRIu32 "\n", device_count);
	for (device_index = 0; device_index < device_count; ++device_index)
	{
		VkPhysicalDeviceProperties properties;
		VkPhysicalDeviceFeatures features;
		VkPhysicalDeviceMemoryProperties memory;
		VkQueueFamilyProperties *queues = NULL;
		uint32_t queue_count = 0;
		uint32_t queue_index;
		uint32_t heap_index;
		uint64_t heap_bytes = 0;
		uint64_t device_local_heap_bytes = 0;

		vkGetPhysicalDeviceProperties(devices[device_index], &properties);
		vkGetPhysicalDeviceFeatures(devices[device_index], &features);
		vkGetPhysicalDeviceMemoryProperties(devices[device_index], &memory);

		for (heap_index = 0; heap_index < memory.memoryHeapCount; ++heap_index)
		{
			heap_bytes += memory.memoryHeaps[heap_index].size;
			if ((memory.memoryHeaps[heap_index].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0)
			{
				device_local_heap_bytes += memory.memoryHeaps[heap_index].size;
			}
		}

		fprintf(file, "\nGPU[%" PRIu32 "] name=%s\n", device_index, properties.deviceName);
		fprintf(
			file,
			"  type=%s vendorID=0x%04" PRIx32 " deviceID=0x%04" PRIx32 "\n",
			silk_android_debug_vk_device_type(properties.deviceType),
			properties.vendorID,
			properties.deviceID);
		fprintf(
			file,
			"  API=%u.%u.%u driverVersion=0x%08" PRIx32 "\n",
			VK_API_VERSION_MAJOR(properties.apiVersion),
			VK_API_VERSION_MINOR(properties.apiVersion),
			VK_API_VERSION_PATCH(properties.apiVersion),
			properties.driverVersion);
		fprintf(
			file,
			"  maxImageDimension2D=%" PRIu32 " maxStorageBufferRange=%" PRIu32 "\n",
			properties.limits.maxImageDimension2D,
			properties.limits.maxStorageBufferRange);
		fprintf(
			file,
			"  timestampPeriodNs=%.6f timestampComputeAndGraphics=%u\n",
			properties.limits.timestampPeriod,
			properties.limits.timestampComputeAndGraphics ? 1U : 0U);
		fprintf(
			file,
			"  samplerAnisotropy=%u shaderInt64=%u shaderFloat64=%u\n",
			features.samplerAnisotropy ? 1U : 0U,
			features.shaderInt64 ? 1U : 0U,
			features.shaderFloat64 ? 1U : 0U);
		fprintf(
			file,
			"  memoryHeapBytes=%" PRIu64 " deviceLocalHeapBytes=%" PRIu64 "\n",
			heap_bytes,
			device_local_heap_bytes);
		fprintf(
			file,
			"  VK_KHR_swapchain=%s\n",
			silk_android_debug_has_swapchain_extension(devices[device_index]) ? "yes" : "no");

		vkGetPhysicalDeviceQueueFamilyProperties(devices[device_index], &queue_count, NULL);
		if (queue_count > 0)
		{
			queues = (VkQueueFamilyProperties *)calloc(queue_count, sizeof(*queues));
		}
		if (queues != NULL)
		{
			vkGetPhysicalDeviceQueueFamilyProperties(devices[device_index], &queue_count, queues);
			for (queue_index = 0; queue_index < queue_count; ++queue_index)
			{
				fprintf(
					file,
					"  queue[%" PRIu32 "] count=%" PRIu32 " flags=0x%08" PRIx32 " timestampValidBits=%" PRIu32 "\n",
					queue_index,
					queues[queue_index].queueCount,
					queues[queue_index].queueFlags,
					queues[queue_index].timestampValidBits);
			}
		}
		else
		{
			fprintf(file, "  queue families=unavailable\n");
		}
		free(queues);
	}

	free(devices);
	vkDestroyInstance(instance, NULL);
}

static FILE *silk_android_debug_log_file;
static volatile sig_atomic_t silk_android_debug_log_fd = -1;
static int silk_android_debug_log_session_ready;
static const int silk_android_debug_fatal_signals[] = {
	SIGABRT,
	SIGBUS,
	SIGFPE,
	SIGILL,
	SIGSEGV
};
static struct sigaction silk_android_debug_previous_signal_actions[
	sizeof(silk_android_debug_fatal_signals) / sizeof(silk_android_debug_fatal_signals[0])];
static size_t silk_android_debug_installed_signal_count;

static void silk_android_debug_log_sync(void)
{
	if (silk_android_debug_log_file == NULL)
	{
		return;
	}

	if (fflush(silk_android_debug_log_file) != 0)
	{
		__android_log_print(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "debug.log fflush failed: errno=%d.", errno);
		return;
	}

	if (fsync(fileno(silk_android_debug_log_file)) != 0)
	{
		__android_log_print(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "debug.log fsync failed: errno=%d.", errno);
	}
}

static void silk_android_debug_log_signal_safe_write(int fd, const char *text, size_t length)
{
	while (length > 0)
	{
		ssize_t written = write(fd, text, length);
		if (written <= 0)
		{
			return;
		}

		text += written;
		length -= (size_t)written;
	}
}

static void silk_android_debug_log_fatal_signal_handler(int signal_number)
{
	static const char prefix[] = "\n[FATAL] Caught synchronous fatal signal ";
	static const char suffix[] = "; process termination follows.\n";
	char digits[16];
	size_t digit_count = 0;
	unsigned int value = (unsigned int)signal_number;
	int fd = (int)silk_android_debug_log_fd;

	if (fd >= 0)
	{
		do
		{
			digits[digit_count++] = (char)('0' + (value % 10U));
			value /= 10U;
		}
		while (value != 0U && digit_count < sizeof(digits));

		silk_android_debug_log_signal_safe_write(fd, prefix, sizeof(prefix) - 1U);
		while (digit_count > 0)
		{
			char digit = digits[--digit_count];
			silk_android_debug_log_signal_safe_write(fd, &digit, 1U);
		}
		silk_android_debug_log_signal_safe_write(fd, suffix, sizeof(suffix) - 1U);
		(void)fsync(fd);
	}

	(void)kill(getpid(), signal_number);
}

static void silk_android_debug_log_install_fatal_signal_handlers(void)
{
	struct sigaction action;
	size_t index;

	memset(&action, 0, sizeof(action));
	action.sa_handler = silk_android_debug_log_fatal_signal_handler;
	action.sa_flags = SA_RESETHAND;
	sigemptyset(&action.sa_mask);
	silk_android_debug_installed_signal_count = 0;

	for (index = 0;
		index < sizeof(silk_android_debug_fatal_signals) / sizeof(silk_android_debug_fatal_signals[0]);
		++index)
	{
		if (sigaction(
			silk_android_debug_fatal_signals[index],
			&action,
			&silk_android_debug_previous_signal_actions[index]) != 0)
		{
			__android_log_print(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_LOG_TAG,
				"Could not install fatal signal handler for signal %d: errno=%d.",
				silk_android_debug_fatal_signals[index],
				errno);
			break;
		}

		++silk_android_debug_installed_signal_count;
	}
}

static void silk_android_debug_write_system_info(JNIEnv *env, FILE *file, ANativeActivity *activity)
{
	struct timespec timestamp;
	struct tm utc_time;
	struct utsname kernel;
	long online_cpus;
	long configured_cpus;
	long page_size;

	if (clock_gettime(CLOCK_REALTIME, &timestamp) == 0 &&
		gmtime_r(&timestamp.tv_sec, &utc_time) != NULL)
	{
		char timestamp_text[64];
		if (strftime(timestamp_text, sizeof(timestamp_text), "%Y-%m-%dT%H:%M:%SZ", &utc_time) > 0)
		{
			fprintf(file, "Silk Android debug log\nTimestamp UTC=%s\n", timestamp_text);
		}
	}
	else
	{
		fprintf(file, "Silk Android debug log\nTimestamp UTC=unavailable\n");
	}

	fprintf(
		file,
		"Log path=%s\nBuild mode=Debug\nNativeActivity sdkVersion=%d\n",
		SILK_ANDROID_DEBUG_LOG_PATH,
		activity != NULL ? activity->sdkVersion : -1);
	silk_android_debug_write_android_info(env, file);

	fprintf(file, "\n[Kernel]\n");
	if (uname(&kernel) == 0)
	{
		fprintf(
			file,
			"sysname=%s release=%s version=%s machine=%s\n",
			kernel.sysname,
			kernel.release,
			kernel.version,
			kernel.machine);
	}
	else
	{
		fprintf(file, "uname unavailable: errno=%d\n", errno);
	}

	online_cpus = sysconf(_SC_NPROCESSORS_ONLN);
	configured_cpus = sysconf(_SC_NPROCESSORS_CONF);
	page_size = sysconf(_SC_PAGESIZE);
	fprintf(
		file,
		"onlineCPUs=%ld configuredCPUs=%ld pageSizeBytes=%ld pointerBits=%zu\n",
		online_cpus,
		configured_cpus,
		page_size,
		sizeof(void *) * 8U);
#ifdef __aarch64__
	fprintf(file, "compileArchitecture=AArch64\n");
#else
	fprintf(file, "compileArchitecture=not-AArch64\n");
#endif
	silk_android_debug_write_cpu_info(file);
	silk_android_debug_write_gpu_info(file);
}

int silk_android_debug_log_start(ANativeActivity *activity)
{
	JNIEnv *env;
	int attached;
	int access;
	int fd;
	FILE *file;

	if (silk_android_debug_log_file != NULL)
	{
		return silk_android_debug_log_session_ready ?
			1 : silk_android_debug_log_begin_session(activity);
	}

	if (!silk_android_debug_get_env(activity, &env, &attached))
	{
		return 0;
	}

	access = silk_android_debug_has_storage_access(env);
	if (access != 1)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Cannot start %s logger: all-files access status=%d.",
			SILK_ANDROID_DEBUG_LOG_PATH,
			access);
		silk_android_debug_release_env(activity, attached);
		return 0;
	}

	fd = open(SILK_ANDROID_DEBUG_LOG_PATH, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
	if (fd < 0)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Cannot truncate/open %s: errno=%d (%s).",
			SILK_ANDROID_DEBUG_LOG_PATH,
			errno,
			strerror(errno));
		silk_android_debug_release_env(activity, attached);
		return 0;
	}

	file = fdopen(fd, "w");
	if (file == NULL)
	{
		int saved_errno = errno;
		close(fd);
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"fdopen failed: errno=%d (%s).",
			saved_errno,
			strerror(saved_errno));
		silk_android_debug_release_env(activity, attached);
		return 0;
	}

	silk_android_debug_log_file = file;
	silk_android_debug_log_fd = fd;
	silk_android_debug_log_session_ready = 1;
	silk_android_debug_install_fatal_signal_handlers();
	silk_android_debug_write_system_info(env, file, activity);
	silk_android_debug_log_sync();
	__android_log_print(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "Started and truncated %s.", SILK_ANDROID_DEBUG_LOG_PATH);
	silk_android_debug_release_env(activity, attached);
	return 1;
}

int silk_android_debug_log_begin_session(ANativeActivity *activity)
{
	JNIEnv *env;
	int attached;
	int access;
	int fd;

	if (silk_android_debug_log_file == NULL)
	{
		return silk_android_debug_log_start(activity);
	}

	silk_android_debug_log_session_ready = 0;
	silk_android_debug_log_fd = -1;
	if (!silk_android_debug_get_env(activity, &env, &attached))
	{
		return 0;
	}

	access = silk_android_debug_has_storage_access(env);
	if (access != 1)
	{
		silk_android_debug_log_session_ready = 0;
		silk_android_debug_log_fd = -1;
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Cannot reset %s logger session: all-files access status=%d.",
			SILK_ANDROID_DEBUG_LOG_PATH,
			access);
		silk_android_debug_release_env(activity, attached);
		return 0;
	}

	fd = fileno(silk_android_debug_log_file);
	if (fflush(silk_android_debug_log_file) != 0 ||
		ftruncate(fd, 0) != 0 ||
		fseek(silk_android_debug_log_file, 0, SEEK_SET) != 0)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Cannot fully reset %s for a new NativeActivity session: errno=%d (%s).",
			SILK_ANDROID_DEBUG_LOG_PATH,
			errno,
			strerror(errno));
		silk_android_debug_release_env(activity, attached);
		return 0;
	}

	silk_android_debug_log_fd = fd;
	silk_android_debug_log_session_ready = 1;
	silk_android_debug_write_system_info(env, silk_android_debug_log_file, activity);
	silk_android_debug_log_sync();
	__android_log_print(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "Truncated %s for a new NativeActivity session.", SILK_ANDROID_DEBUG_LOG_PATH);
	silk_android_debug_release_env(activity, attached);
	return 1;
}

void silk_android_debug_log_event(const char *message)
{
	struct timespec timestamp;

	if (silk_android_debug_log_file == NULL || !silk_android_debug_log_session_ready || message == NULL)
	{
		return;
	}

	if (clock_gettime(CLOCK_MONOTONIC, &timestamp) == 0)
	{
		fprintf(
			silk_android_debug_log_file,
			"\n[EVENT] monotonic=%" PRIu64 ".%09ld %s\n",
			(uint64_t)timestamp.tv_sec,
			timestamp.tv_nsec,
			message);
	}
	else
	{
		fprintf(silk_android_debug_log_file, "\n[EVENT] monotonic=unavailable %s\n", message);
	}

	silk_android_debug_log_sync();
}

void silk_android_debug_log_finish(const char *reason)
{
	if (reason == NULL)
	{
		reason = "unspecified";
	}

	silk_android_debug_log_event(reason);
	silk_android_debug_log_event("NativeActivity native event loop ended.");
	__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity native event loop ended; debug log remains available.");
}
