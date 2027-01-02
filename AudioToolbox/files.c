/* SPDX-License-Identifier: Apache-2.0 */
#include "files.h"

#include <math.h>
#include <string.h>

static uint16_t read_le16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_le32(const uint8_t *p)
{
	return (uint32_t)p[0] |
	       ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static uint16_t read_be16(const uint8_t *p)
{
	return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint32_t read_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) |
	       ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8) |
	       (uint32_t)p[3];
}

static uint64_t read_be64(const uint8_t *p)
{
	return ((uint64_t)read_be32(p) << 32) | (uint64_t)read_be32(p + 4);
}

static double read_be_f64(const uint8_t *p)
{
	uint64_t u = read_be64(p);
	double d;
	memcpy(&d, &u, sizeof(d));
	return d;
}

/* Decode big-endian 80-bit IEEE 754 extended float (used in AIFF/AIFF-C COMM). */
static double read_be_ext80(const uint8_t *p)
{
	int sign = (p[0] & 0x80) ? -1 : 1;
	int exp = (((int)p[0] & 0x7F) << 8) | (int)p[1];
	uint64_t mant = read_be64(p + 2);
	if (exp == 0 && mant == 0)
		return 0.0;
	if (exp == 0x7FFF)
		return 0.0;
	double val = ldexp((double)mant, exp - 16383 - 63);
	return sign * val;
}

static void finish_frames(gat_audio_info_t *out)
{
	size_t bpf = (size_t)out->channels * (size_t)(out->bits_per_sample / 8);
	out->frame_count = bpf > 0 ? (uint64_t)(out->data_size / bpf) : 0;
}

static int parse_wav(const uint8_t *b, size_t size, gat_audio_info_t *out)
{
	if (size < 12)
		return -1;
	uint32_t riff_size = read_le32(b + 4);
	size_t end = size;
	if (riff_size >= 4 && (size_t)riff_size + 8 <= size)
		end = (size_t)riff_size + 8;

	int got_fmt = 0, got_data = 0;
	size_t pos = 12;
	while (pos + 8 <= end) {
		const uint8_t *id = b + pos;
		uint32_t csize = read_le32(b + pos + 4);
		pos += 8;
		if (csize > end - pos)
			return -1;

		if (memcmp(id, "fmt ", 4) == 0) {
			if (csize < 16)
				return -1;
			uint16_t tag = read_le16(b + pos);
			uint16_t ch = read_le16(b + pos + 2);
			uint32_t sr = read_le32(b + pos + 4);
			uint16_t bps = read_le16(b + pos + 14);
			if (tag != 1 && tag != 3)
				return -1;
			if (ch == 0 || sr == 0 || bps == 0 || (bps % 8) != 0)
				return -1;
			out->kind = GAT_AUDIO_WAV;
			out->is_float = (tag == 3) ? 1 : 0;
			out->is_big_endian = 0;
			out->channels = ch;
			out->sample_rate = (double)sr;
			out->bits_per_sample = bps;
			got_fmt = 1;
		} else if (memcmp(id, "data", 4) == 0) {
			out->data = b + pos;
			out->data_size = csize;
			got_data = 1;
		}
		size_t step = (size_t)csize + (csize & 1u);
		if (step > end - pos)
			break;
		pos += step;
	}
	if (!got_fmt || !got_data)
		return -1;
	finish_frames(out);
	return 0;
}

static int parse_aiff(const uint8_t *b, size_t size, int is_aifc, gat_audio_info_t *out)
{
	if (size < 12)
		return -1;
	uint32_t form_size = read_be32(b + 4);
	size_t end = size;
	if (form_size >= 4 && (size_t)form_size + 8 <= size)
		end = (size_t)form_size + 8;

	int got_comm = 0, got_ssnd = 0;
	size_t pos = 12;
	while (pos + 8 <= end) {
		const uint8_t *id = b + pos;
		uint32_t csize = read_be32(b + pos + 4);
		pos += 8;
		if (csize > end - pos)
			return -1;

		if (memcmp(id, "COMM", 4) == 0) {
			if (csize < (is_aifc ? 22u : 18u))
				return -1;
			uint16_t ch = read_be16(b + pos);
			uint16_t bps = read_be16(b + pos + 6);
			double sr = read_be_ext80(b + pos + 8);
			if (ch == 0 || sr <= 0.0 || bps == 0 || (bps % 8) != 0)
				return -1;
			int is_float = 0;
			int is_be = 1;
			if (is_aifc) {
				const uint8_t *comp = b + pos + 18;
				if (memcmp(comp, "NONE", 4) == 0) {
					is_float = 0; is_be = 1;
				} else if (memcmp(comp, "sowt", 4) == 0) {
					is_float = 0; is_be = 0;
				} else if (memcmp(comp, "fl32", 4) == 0 || memcmp(comp, "fl64", 4) == 0) {
					is_float = 1; is_be = 1;
				} else {
					return -1;
				}
			}
			out->kind = is_aifc ? GAT_AUDIO_AIFC : GAT_AUDIO_AIFF;
			out->channels = ch;
			out->bits_per_sample = bps;
			out->sample_rate = sr;
			out->is_float = is_float;
			out->is_big_endian = is_be;
			got_comm = 1;
		} else if (memcmp(id, "SSND", 4) == 0) {
			if (csize < 8)
				return -1;
			uint32_t offset = read_be32(b + pos);
			if (8u + offset > csize)
				return -1;
			out->data = b + pos + 8 + offset;
			out->data_size = (size_t)csize - 8 - offset;
			got_ssnd = 1;
		}
		size_t step = (size_t)csize + (csize & 1u);
		if (step > end - pos)
			break;
		pos += step;
	}
	if (!got_comm || !got_ssnd)
		return -1;
	finish_frames(out);
	return 0;
}

static int parse_caf(const uint8_t *b, size_t size, gat_audio_info_t *out)
{
	if (size < 8)
		return -1;
	uint16_t ver = read_be16(b + 4);
	if (ver != 1)
		return -1;

	int got_desc = 0, got_data = 0;
	size_t pos = 8;
	while (pos + 12 <= size) {
		const uint8_t *id = b + pos;
		int64_t raw_size = (int64_t)read_be64(b + pos + 4);
		pos += 12;
		size_t csize;
		if (raw_size == -1) {
			csize = size - pos;
		} else if (raw_size < 0 || (uint64_t)raw_size > size - pos) {
			return -1;
		} else {
			csize = (size_t)raw_size;
		}

		if (memcmp(id, "desc", 4) == 0) {
			if (csize < 32)
				return -1;
			double sr = read_be_f64(b + pos);
			const uint8_t *fmt = b + pos + 8;
			uint32_t flags = read_be32(b + pos + 12);
			uint32_t ch = read_be32(b + pos + 24);
			uint32_t bps = read_be32(b + pos + 28);
			if (memcmp(fmt, "lpcm", 4) != 0)
				return -1;
			if (sr <= 0.0 || ch == 0 || bps == 0 || (bps % 8) != 0)
				return -1;
			out->kind = GAT_AUDIO_CAF;
			out->sample_rate = sr;
			out->channels = ch;
			out->bits_per_sample = bps;
			out->is_float = (flags & 1u) != 0;
			out->is_big_endian = (flags & 2u) == 0;
			got_desc = 1;
		} else if (memcmp(id, "data", 4) == 0) {
			if (csize < 4)
				return -1;
			out->data = b + pos + 4; /* skip 4-byte edit count */
			out->data_size = csize - 4;
			got_data = 1;
		}
		if (raw_size == -1)
			break;
		pos += csize;
	}
	if (!got_desc || !got_data)
		return -1;
	finish_frames(out);
	return 0;
}

static int parse_au(const uint8_t *b, size_t size, gat_audio_info_t *out)
{
	if (size < 24)
		return -1;
	uint32_t data_off = read_be32(b + 4);
	uint32_t data_sz = read_be32(b + 8);
	uint32_t enc = read_be32(b + 12);
	uint32_t sr = read_be32(b + 16);
	uint32_t ch = read_be32(b + 20);
	if (data_off < 24 || data_off > size || sr == 0 || ch == 0)
		return -1;

	uint32_t bps = 0;
	int is_float = 0;
	switch (enc) {
	case 2: bps = 8;  is_float = 0; break;
	case 3: bps = 16; is_float = 0; break;
	case 4: bps = 24; is_float = 0; break;
	case 5: bps = 32; is_float = 0; break;
	case 6: bps = 32; is_float = 1; break;
	case 7: bps = 64; is_float = 1; break;
	default: return -1;
	}

	size_t avail = size - data_off;
	if (data_sz == 0xFFFFFFFFu)
		data_sz = (uint32_t)avail;
	else if (data_sz > avail)
		return -1;

	out->kind = GAT_AUDIO_AU;
	out->sample_rate = (double)sr;
	out->channels = ch;
	out->bits_per_sample = bps;
	out->is_float = is_float;
	out->is_big_endian = 1;
	out->data = b + data_off;
	out->data_size = data_sz;
	finish_frames(out);
	return 0;
}

int gat_audio_file_parse(const void *data, size_t size, gat_audio_info_t *out)
{
	if (!data || !out || size < 12)
		return -1;
	memset(out, 0, sizeof(*out));
	const uint8_t *b = (const uint8_t *)data;

	if (memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WAVE", 4) == 0)
		return parse_wav(b, size, out);
	if (memcmp(b, "FORM", 4) == 0 && memcmp(b + 8, "AIFF", 4) == 0)
		return parse_aiff(b, size, 0, out);
	if (memcmp(b, "FORM", 4) == 0 && memcmp(b + 8, "AIFC", 4) == 0)
		return parse_aiff(b, size, 1, out);
	if (memcmp(b, "caff", 4) == 0)
		return parse_caf(b, size, out);
	if (memcmp(b, ".snd", 4) == 0)
		return parse_au(b, size, out);

	return -1;
}

const char *gat_audio_kind_name(gat_audio_kind_t kind)
{
	switch (kind) {
	case GAT_AUDIO_WAV:  return "WAV";
	case GAT_AUDIO_AIFF: return "AIFF";
	case GAT_AUDIO_AIFC: return "AIFF-C";
	case GAT_AUDIO_CAF:  return "CAF";
	case GAT_AUDIO_AU:   return "AU";
	case GAT_AUDIO_UNKNOWN:
	default:             return "unknown";
	}
}
