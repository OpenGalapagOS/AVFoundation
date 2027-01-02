#include "convert.h"

#include <math.h>
#include <string.h>

size_t at_pcm_sample_bytes(at_sample_format_t fmt) {
    switch (fmt) {
    case AT_FMT_S8:
    case AT_FMT_U8:
        return 1;
    case AT_FMT_S16:
        return 2;
    case AT_FMT_S24:
        return 3;
    case AT_FMT_S32:
    case AT_FMT_F32:
        return 4;
    case AT_FMT_F64:
        return 8;
    default:
        return 0;
    }
}

int at_pcm_desc_valid(const at_pcm_desc_t *desc) {
    if (!desc) {
        return 0;
    }
    if (!isfinite(desc->sample_rate) || desc->sample_rate <= 0.0) {
        return 0;
    }
    if (desc->channels == 0 || desc->channels > 64) {
        return 0;
    }
    return at_pcm_sample_bytes(desc->format) != 0;
}

size_t at_pcm_frame_bytes(const at_pcm_desc_t *desc) {
    if (!at_pcm_desc_valid(desc)) {
        return 0;
    }
    size_t sb = at_pcm_sample_bytes(desc->format);
    if (sb == 0 || desc->channels > SIZE_MAX / sb) {
        return 0;
    }
    return sb * (size_t)desc->channels;
}

static uint16_t read_u16(const uint8_t *p, int be) {
    if (be) {
        return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
    }
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_u32(const uint8_t *p, int be) {
    if (be) {
        return ((uint32_t)p[0] << 24) |
               ((uint32_t)p[1] << 16) |
               ((uint32_t)p[2] << 8) |
               (uint32_t)p[3];
    }
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t read_u64(const uint8_t *p, int be) {
    if (be) {
        return ((uint64_t)read_u32(p, 1) << 32) | (uint64_t)read_u32(p + 4, 1);
    }
    return (uint64_t)read_u32(p, 0) | ((uint64_t)read_u32(p + 4, 0) << 32);
}

static void write_u16(uint8_t *p, uint16_t v, int be) {
    if (be) {
        p[0] = (uint8_t)(v >> 8);
        p[1] = (uint8_t)(v & 0xFFu);
    } else {
        p[0] = (uint8_t)(v & 0xFFu);
        p[1] = (uint8_t)(v >> 8);
    }
}

static void write_u32(uint8_t *p, uint32_t v, int be) {
    if (be) {
        p[0] = (uint8_t)(v >> 24);
        p[1] = (uint8_t)((v >> 16) & 0xFFu);
        p[2] = (uint8_t)((v >> 8) & 0xFFu);
        p[3] = (uint8_t)(v & 0xFFu);
    } else {
        p[0] = (uint8_t)(v & 0xFFu);
        p[1] = (uint8_t)((v >> 8) & 0xFFu);
        p[2] = (uint8_t)((v >> 16) & 0xFFu);
        p[3] = (uint8_t)(v >> 24);
    }
}

static void write_u64(uint8_t *p, uint64_t v, int be) {
    if (be) {
        write_u32(p, (uint32_t)(v >> 32), 1);
        write_u32(p + 4, (uint32_t)(v & 0xFFFFFFFFu), 1);
    } else {
        write_u32(p, (uint32_t)(v & 0xFFFFFFFFu), 0);
        write_u32(p + 4, (uint32_t)(v >> 32), 0);
    }
}

static double clamp_unit(double v) {
    if (!isfinite(v)) {
        return 0.0;
    }
    if (v > 1.0) {
        return 1.0;
    }
    if (v < -1.0) {
        return -1.0;
    }
    return v;
}

static double decode_sample(const uint8_t *p, at_sample_format_t fmt, int be) {
    switch (fmt) {
    case AT_FMT_S8: {
        int8_t v;
        memcpy(&v, p, 1);
        return (double)v / 128.0;
    }
    case AT_FMT_U8: {
        uint8_t v = p[0];
        return ((double)v - 128.0) / 128.0;
    }
    case AT_FMT_S16: {
        uint16_t u = read_u16(p, be);
        int16_t v;
        memcpy(&v, &u, sizeof(v));
        return (double)v / 32768.0;
    }
    case AT_FMT_S24: {
        uint32_t u;
        if (be) {
            u = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
        } else {
            u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
        }
        if (u & 0x00800000u) {
            u |= 0xFF000000u;
        }
        int32_t v;
        memcpy(&v, &u, sizeof(v));
        return (double)v / 8388608.0;
    }
    case AT_FMT_S32: {
        uint32_t u = read_u32(p, be);
        int32_t v;
        memcpy(&v, &u, sizeof(v));
        return (double)v / 2147483648.0;
    }
    case AT_FMT_F32: {
        uint32_t u = read_u32(p, be);
        float v;
        memcpy(&v, &u, sizeof(v));
        return (double)v;
    }
    case AT_FMT_F64: {
        uint64_t u = read_u64(p, be);
        double v;
        memcpy(&v, &u, sizeof(v));
        return v;
    }
    default:
        return 0.0;
    }
}

static void encode_sample(uint8_t *p, at_sample_format_t fmt, int be, double sample) {
    switch (fmt) {
    case AT_FMT_S8: {
        double scaled = llround(clamp_unit(sample) * 128.0);
        if (scaled > 127.0) {
            scaled = 127.0;
        } else if (scaled < -128.0) {
            scaled = -128.0;
        }
        int8_t v = (int8_t)scaled;
        memcpy(p, &v, 1);
        break;
    }
    case AT_FMT_U8: {
        double scaled = llround(clamp_unit(sample) * 128.0 + 128.0);
        if (scaled > 255.0) {
            scaled = 255.0;
        } else if (scaled < 0.0) {
            scaled = 0.0;
        }
        p[0] = (uint8_t)scaled;
        break;
    }
    case AT_FMT_S16: {
        double scaled = llround(clamp_unit(sample) * 32768.0);
        if (scaled > 32767.0) {
            scaled = 32767.0;
        } else if (scaled < -32768.0) {
            scaled = -32768.0;
        }
        int16_t v = (int16_t)scaled;
        uint16_t u;
        memcpy(&u, &v, sizeof(u));
        write_u16(p, u, be);
        break;
    }
    case AT_FMT_S24: {
        double scaled = llround(clamp_unit(sample) * 8388608.0);
        if (scaled > 8388607.0) {
            scaled = 8388607.0;
        } else if (scaled < -8388608.0) {
            scaled = -8388608.0;
        }
        int32_t v = (int32_t)scaled;
        uint32_t u;
        memcpy(&u, &v, sizeof(u));
        if (be) {
            p[0] = (uint8_t)((u >> 16) & 0xFFu);
            p[1] = (uint8_t)((u >> 8) & 0xFFu);
            p[2] = (uint8_t)(u & 0xFFu);
        } else {
            p[0] = (uint8_t)(u & 0xFFu);
            p[1] = (uint8_t)((u >> 8) & 0xFFu);
            p[2] = (uint8_t)((u >> 16) & 0xFFu);
        }
        break;
    }
    case AT_FMT_S32: {
        double scaled = llround(clamp_unit(sample) * 2147483648.0);
        if (scaled > 2147483647.0) {
            scaled = 2147483647.0;
        } else if (scaled < -2147483648.0) {
            scaled = -2147483648.0;
        }
        int32_t v = (int32_t)scaled;
        uint32_t u;
        memcpy(&u, &v, sizeof(u));
        write_u32(p, u, be);
        break;
    }
    case AT_FMT_F32: {
        float v = (float)sample;
        uint32_t u;
        memcpy(&u, &v, sizeof(u));
        write_u32(p, u, be);
        break;
    }
    case AT_FMT_F64: {
        uint64_t u;
        memcpy(&u, &sample, sizeof(u));
        write_u64(p, u, be);
        break;
    }
    default:
        break;
    }
}

static double sample_at(const uint8_t *src_bytes,
                        const at_pcm_desc_t *src,
                        size_t frame_bytes,
                        size_t sample_bytes,
                        size_t frame_idx,
                        uint32_t ch) {
    const uint8_t *p = src_bytes + frame_idx * frame_bytes + (size_t)ch * sample_bytes;
    return decode_sample(p, src->format, src->big_endian);
}

static double map_channel(const uint8_t *src_bytes,
                          const at_pcm_desc_t *src,
                          size_t src_frame_bytes,
                          size_t src_sample_bytes,
                          size_t frame_idx,
                          uint32_t dst_ch,
                          uint32_t dst_channels) {
    if (src->channels == dst_channels) {
        return sample_at(src_bytes, src, src_frame_bytes, src_sample_bytes, frame_idx, dst_ch);
    }
    if (src->channels == 1 && dst_channels == 2) {
        return sample_at(src_bytes, src, src_frame_bytes, src_sample_bytes, frame_idx, 0);
    }
    if (src->channels == 2 && dst_channels == 1) {
        double l = sample_at(src_bytes, src, src_frame_bytes, src_sample_bytes, frame_idx, 0);
        double r = sample_at(src_bytes, src, src_frame_bytes, src_sample_bytes, frame_idx, 1);
        return 0.5 * (l + r);
    }
    if (dst_ch < src->channels) {
        return sample_at(src_bytes, src, src_frame_bytes, src_sample_bytes, frame_idx, dst_ch);
    }
    return 0.0;
}

size_t at_pcm_output_frames(const at_pcm_desc_t *src,
                            const at_pcm_desc_t *dst,
                            size_t src_frames) {
    if (!at_pcm_desc_valid(src) || !at_pcm_desc_valid(dst)) {
        return 0;
    }
    if (src_frames == 0) {
        return 0;
    }
    if (src->sample_rate == dst->sample_rate) {
        return src_frames;
    }
    double ratio = dst->sample_rate / src->sample_rate;
    double est = (double)src_frames * ratio;
    if (!isfinite(est) || est <= 0.0 || est > (double)(SIZE_MAX - 1)) {
        return 0;
    }
    size_t out = (size_t)llround(est);
    return out == 0 ? 1 : out;
}

int at_pcm_convert(const at_pcm_desc_t *src,
                   const void *src_data,
                   size_t src_frames,
                   const at_pcm_desc_t *dst,
                   void *dst_data,
                   size_t dst_cap_frames,
                   size_t *out_frames) {
    if (!at_pcm_desc_valid(src) || !at_pcm_desc_valid(dst)) {
        return AT_CONVERT_ERR_INVALID;
    }
    if (src_frames == 0) {
        if (out_frames) {
            *out_frames = 0;
        }
        return AT_CONVERT_OK;
    }
    if (!src_data || !dst_data) {
        return AT_CONVERT_ERR_INVALID;
    }

    size_t src_sb = at_pcm_sample_bytes(src->format);
    size_t dst_sb = at_pcm_sample_bytes(dst->format);
    size_t src_fb = at_pcm_frame_bytes(src);
    size_t dst_fb = at_pcm_frame_bytes(dst);
    if (src_fb == 0 || dst_fb == 0) {
        return AT_CONVERT_ERR_OVERFLOW;
    }
    if (src_frames > SIZE_MAX / src_fb) {
        return AT_CONVERT_ERR_OVERFLOW;
    }

    size_t needed = at_pcm_output_frames(src, dst, src_frames);
    if (needed == 0) {
        return AT_CONVERT_ERR_OVERFLOW;
    }
    if (needed > dst_cap_frames) {
        return AT_CONVERT_ERR_SMALL_BUF;
    }
    if (needed > SIZE_MAX / dst_fb) {
        return AT_CONVERT_ERR_OVERFLOW;
    }

    const uint8_t *src_bytes = (const uint8_t *)src_data;
    uint8_t *dst_bytes = (uint8_t *)dst_data;

    int same_rate = (src->sample_rate == dst->sample_rate);
    double step = same_rate ? 1.0 : (src->sample_rate / dst->sample_rate);

    for (size_t i = 0; i < needed; ++i) {
        uint8_t *dst_frame = dst_bytes + i * dst_fb;
        if (same_rate) {
            for (uint32_t ch = 0; ch < dst->channels; ++ch) {
                double s = map_channel(src_bytes, src, src_fb, src_sb, i, ch, dst->channels);
                encode_sample(dst_frame + (size_t)ch * dst_sb, dst->format, dst->big_endian, s);
            }
        } else {
            double pos = (double)i * step;
            size_t idx0 = (size_t)floor(pos);
            if (idx0 >= src_frames) {
                idx0 = src_frames - 1;
            }
            size_t idx1 = (idx0 + 1 < src_frames) ? (idx0 + 1) : idx0;
            double frac = pos - (double)idx0;
            if (frac < 0.0) {
                frac = 0.0;
            } else if (frac > 1.0) {
                frac = 1.0;
            }
            for (uint32_t ch = 0; ch < dst->channels; ++ch) {
                double s0 = map_channel(src_bytes, src, src_fb, src_sb, idx0, ch, dst->channels);
                double s1 = map_channel(src_bytes, src, src_fb, src_sb, idx1, ch, dst->channels);
                double s = s0 + (s1 - s0) * frac;
                encode_sample(dst_frame + (size_t)ch * dst_sb, dst->format, dst->big_endian, s);
            }
        }
    }

    if (out_frames) {
        *out_frames = needed;
    }
    return AT_CONVERT_OK;
}
