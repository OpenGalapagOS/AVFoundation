#ifndef AUDIOTOOLBOX_CONVERT_H
#define AUDIOTOOLBOX_CONVERT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum at_sample_format {
    AT_FMT_S8 = 1,
    AT_FMT_U8 = 2,
    AT_FMT_S16 = 3,
    AT_FMT_S24 = 4,
    AT_FMT_S32 = 5,
    AT_FMT_F32 = 6,
    AT_FMT_F64 = 7
} at_sample_format_t;

typedef struct at_pcm_desc {
    double sample_rate;
    uint32_t channels;
    at_sample_format_t format;
    int big_endian;
} at_pcm_desc_t;

enum {
    AT_CONVERT_OK = 0,
    AT_CONVERT_ERR_INVALID = -1,
    AT_CONVERT_ERR_SMALL_BUF = -2,
    AT_CONVERT_ERR_OVERFLOW = -3
};

size_t at_pcm_sample_bytes(at_sample_format_t fmt);
size_t at_pcm_frame_bytes(const at_pcm_desc_t *desc);
int at_pcm_desc_valid(const at_pcm_desc_t *desc);

/* Returns expected output frame count for linear resampling, or 0 on invalid input/overflow. */
size_t at_pcm_output_frames(const at_pcm_desc_t *src,
                            const at_pcm_desc_t *dst,
                            size_t src_frames);

/* Converts interleaved PCM frames between formats, endianness, channels, and sample rates. */
int at_pcm_convert(const at_pcm_desc_t *src,
                   const void *src_data,
                   size_t src_frames,
                   const at_pcm_desc_t *dst,
                   void *dst_data,
                   size_t dst_cap_frames,
                   size_t *out_frames);

#ifdef __cplusplus
}
#endif

#endif /* AUDIOTOOLBOX_CONVERT_H */
