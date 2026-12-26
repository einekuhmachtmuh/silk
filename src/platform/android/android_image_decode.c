#include "android_image_decode.h"

#include <android/bitmap.h>
#include <android/imagedecoder.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

SilkAndroidImageDecodeResult silk_android_image_decode_asset(
	AAsset *asset,
	const SilkAndroidImageDecodeLimits *limits,
	SilkAndroidDecodedImage *image,
	int *decoder_status)
{
	AImageDecoder *decoder = NULL;
	const AImageDecoderHeaderInfo *header_info = NULL;
	off64_t encoded_size_bytes;
	int32_t width;
	int32_t height;
	int alpha_flags;
	int decoder_result;
	int32_t data_space;
	size_t width_size;
	size_t height_size;
	size_t row_bytes;
	size_t row_stride_bytes;
	size_t pixel_size_bytes;
	uint8_t *pixels = NULL;
	SilkAndroidImageDecodeResult result;

	if (decoder_status != NULL)
		*decoder_status = ANDROID_IMAGE_DECODER_SUCCESS;
	if (asset == NULL || limits == NULL || image == NULL)
		return SILK_ANDROID_IMAGE_DECODE_INVALID_ARGUMENT;
	if (image->pixels != NULL)
		return SILK_ANDROID_IMAGE_DECODE_INVALID_ARGUMENT;
	if (limits->max_encoded_size_bytes == 0u ||
		limits->max_width == 0u ||
		limits->max_height == 0u ||
		limits->max_decoded_size_bytes == 0u)
	{
		return SILK_ANDROID_IMAGE_DECODE_INVALID_LIMITS;
	}

	encoded_size_bytes = AAsset_getLength64(asset);
	if (encoded_size_bytes <= 0)
		return SILK_ANDROID_IMAGE_DECODE_INVALID_ENCODED_LENGTH;
	if ((uint64_t)encoded_size_bytes > limits->max_encoded_size_bytes)
	{
		return SILK_ANDROID_IMAGE_DECODE_ENCODED_SIZE_EXCEEDED;
	}

	decoder_result = AImageDecoder_createFromAAsset(asset, &decoder);
	if (decoder_result != ANDROID_IMAGE_DECODER_SUCCESS)
	{
		if (decoder_status != NULL)
			*decoder_status = decoder_result;
		return SILK_ANDROID_IMAGE_DECODE_CREATE_FAILED;
	}

	if (AImageDecoder_isAnimated(decoder))
	{
		result = SILK_ANDROID_IMAGE_DECODE_ANIMATION_UNSUPPORTED;
		goto cleanup;
	}

	header_info = AImageDecoder_getHeaderInfo(decoder);
	if (header_info == NULL)
	{
		result = SILK_ANDROID_IMAGE_DECODE_INVALID_HEADER;
		goto cleanup;
	}

	width = AImageDecoderHeaderInfo_getWidth(header_info);
	height = AImageDecoderHeaderInfo_getHeight(header_info);
	if (width <= 0 || height <= 0)
	{
		result = SILK_ANDROID_IMAGE_DECODE_INVALID_HEADER;
		goto cleanup;
	}
	if ((uint32_t)width > limits->max_width ||
		(uint32_t)height > limits->max_height)
	{
		result = SILK_ANDROID_IMAGE_DECODE_DIMENSIONS_EXCEEDED;
		goto cleanup;
	}

	alpha_flags = AImageDecoderHeaderInfo_getAlphaFlags(header_info);
	data_space = AImageDecoderHeaderInfo_getDataSpace(header_info);

	decoder_result = AImageDecoder_setAndroidBitmapFormat(
		decoder,
		ANDROID_BITMAP_FORMAT_RGBA_8888);
	if (decoder_result != ANDROID_IMAGE_DECODER_SUCCESS)
	{
		if (decoder_status != NULL)
			*decoder_status = decoder_result;
		result = SILK_ANDROID_IMAGE_DECODE_FORMAT_FAILED;
		goto cleanup;
	}

	decoder_result = AImageDecoder_setUnpremultipliedRequired(
		decoder,
		true);
	if (decoder_result != ANDROID_IMAGE_DECODER_SUCCESS)
	{
		if (decoder_status != NULL)
			*decoder_status = decoder_result;
		result = SILK_ANDROID_IMAGE_DECODE_ALPHA_CONFIGURATION_FAILED;
		goto cleanup;
	}

	width_size = (size_t)width;
	height_size = (size_t)height;
	if (width_size > SIZE_MAX / 4u)
	{
		result = SILK_ANDROID_IMAGE_DECODE_SIZE_OVERFLOW;
		goto cleanup;
	}
	row_bytes = width_size * 4u;
	row_stride_bytes = AImageDecoder_getMinimumStride(decoder);
	if (row_stride_bytes < row_bytes)
	{
		result = SILK_ANDROID_IMAGE_DECODE_INVALID_STRIDE;
		goto cleanup;
	}
	if (height_size > SIZE_MAX / row_stride_bytes)
	{
		result = SILK_ANDROID_IMAGE_DECODE_SIZE_OVERFLOW;
		goto cleanup;
	}
	pixel_size_bytes = row_stride_bytes * height_size;
	if (pixel_size_bytes > limits->max_decoded_size_bytes)
	{
		result = SILK_ANDROID_IMAGE_DECODE_DECODED_SIZE_EXCEEDED;
		goto cleanup;
	}

	pixels = (uint8_t *)malloc(pixel_size_bytes);
	if (pixels == NULL)
	{
		result = SILK_ANDROID_IMAGE_DECODE_ALLOCATION_FAILED;
		goto cleanup;
	}

	decoder_result = AImageDecoder_decodeImage(
		decoder,
		pixels,
		row_stride_bytes,
		pixel_size_bytes);
	if (decoder_result != ANDROID_IMAGE_DECODER_SUCCESS)
	{
		if (decoder_status != NULL)
			*decoder_status = decoder_result;
		result = SILK_ANDROID_IMAGE_DECODE_PIXELS_FAILED;
		goto cleanup;
	}

	AImageDecoder_delete(decoder);
	decoder = NULL;

	image->width = (uint32_t)width;
	image->height = (uint32_t)height;
	image->row_stride_bytes = row_stride_bytes;
	image->pixel_size_bytes = pixel_size_bytes;
	image->data_space = data_space;
	image->has_alpha =
		alpha_flags != ANDROID_BITMAP_FLAGS_ALPHA_OPAQUE;
	image->pixels_are_unpremultiplied = true;
	image->pixels = pixels;
	return SILK_ANDROID_IMAGE_DECODE_SUCCESS;

cleanup:
	if (decoder != NULL)
		AImageDecoder_delete(decoder);
	free(pixels);
	return result;
}

void silk_android_image_release(SilkAndroidDecodedImage *image)
{
	if (image == NULL)
		return;

	free(image->pixels);
	memset(image, 0, sizeof(*image));
}
