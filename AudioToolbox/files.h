/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gat_audio_kind {
	GAT_AUDIO_UNKNOWN = 0,
	GAT_AUDIO_WAV,
	GAT_AUDIO_AIFF,
	GAT_AUDIO_AIFC,
	GAT_AUDIO_CAF,
	GAT_AUDIO_AU,
} gat_audio_kind_t;

typedef struct gat_audio_info {
	gat_audio_kind_t kind;
	double sample_rate;
	uint32_t channels;
	uint32_t bits_per_sample;
	int is_float;
	int is_big_endian;
	const uint8_t *data;   /* Points into caller's buffer */
	size_t data_size;
	uint64_t frame_count;
} gat_audio_info_t;

/* Identify and parse a PCM audio file container (WAV, AIFF, AIFF-C, CAF, AU).
 * Returns 0 on success, -1 on NULL, truncated, corrupt, or unsupported input.
 */
int gat_audio_file_parse(const void *data, size_t size, gat_audio_info_t *out);

const char *gat_audio_kind_name(gat_audio_kind_t kind);

#ifdef __cplusplus
}
#endif
