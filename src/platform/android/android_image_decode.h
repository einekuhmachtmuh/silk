#ifndef SILK_PLATFORM_ANDROID_ANDROID_IMAGE_DECODE_H
#define SILK_PLATFORM_ANDROID_ANDROID_IMAGE_DECODE_H

#include <android/asset_manager.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum SilkAndroidImageDecodeResult
{
	SILK_ANDROID_IMAGE_DECODE_SUCCESS = 0,
	SILK_ANDROID_IMAGE_DECODE_INVALID_ARGUMENT,
	SILK_ANDROID_IMAGE_DECODE_INVALID_LIMITS,
	SILK_ANDROID_IMAGE_DECODE_INVALID_ENCODED_LENGTH,
	SILK_ANDROID_IMAGE_DECODE_ENCODED_SIZE_EXCEEDED,
	SILK_ANDROID_IMAGE_DECODE_CREATE_FAILED,
	SILK_ANDROID_IMAGE_DECODE_ANIMATION_UNSUPPORTED,
	SILK_ANDROID_IMAGE_DECODE_INVALID_HEADER,
	SILK_ANDROID_IMAGE_DECODE_DIMENSIONS_EXCEEDED,
	SILK_ANDROID_IMAGE_DECODE_FORMAT_FAILED,
	SILK_ANDROID_IMAGE_DECODE_ALPHA_CONFIGURATION_FAILED,
	SILK_ANDROID_IMAGE_DECODE_INVALID_STRIDE,
	SILK_ANDROID_IMAGE_DECODE_SIZE_OVERFLOW,
	SILK_ANDROID_IMAGE_DECODE_DECODED_SIZE_EXCEEDED,
	SILK_ANDROID_IMAGE_DECODE_ALLOCATION_FAILED,
	SILK_ANDROID_IMAGE_DECODE_PIXELS_FAILED
} SilkAndroidImageDecodeResult;

typedef struct SilkAndroidImageDecodeLimits
{
	uint64_t max_encoded_size_bytes;
	uint32_t max_width;
	uint32_t max_height;
	size_t max_decoded_size_bytes;
} SilkAndroidImageDecodeLimits;

typedef struct SilkAndroidDecodedImage
{
	uint32_t width;
	uint32_t height;
	size_t row_stride_bytes;
	size_t pixel_size_bytes;
	int32_t data_space;
	bool has_alpha;
	bool pixels_are_unpremultiplied;
	uint8_t *pixels;
} SilkAndroidDecodedImage;

/*
 * Decode one static, manifest-approved AAsset using the Android
 * ANDROID_BITMAP_FORMAT_RGBA_8888 output request. The Android framework maps
 * that request to its native 32-bit N32 color type; its byte order may be
 * RGBA or BGRA depending on the platform build. This helper does not swizzle
 * the returned bytes into a canonical RGBA order. Callers must identify or
 * normalize the channel order and select a matching consumer format.
 *
 * The caller owns the AAsset and must close it only after this function
 * returns. Initialize the output as {0} before first use; release it before
 * reusing it for another decode.
 *
 * The decoder preserves its default ADataSpace and does not request color
 * conversion. Alpha-bearing images are returned unpremultiplied.
 */
SilkAndroidImageDecodeResult silk_android_image_decode_asset(
	AAsset *asset,
	const SilkAndroidImageDecodeLimits *limits,
	SilkAndroidDecodedImage *image,
	int *decoder_status);

/* Release the CPU pixel buffer and reset its metadata. Safe for NULL/empty. */
void silk_android_image_release(SilkAndroidDecodedImage *image);

#endif
