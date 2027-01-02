# SPDX-License-Identifier: Apache-2.0
"""Unit tests for AudioToolbox/files.{c,h} (WAV, AIFF, AIFF-C, CAF, AU)."""

import pathlib
import subprocess
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent.parent


class AudioFilesTest(unittest.TestCase):
    def test_all_pcm_containers(self):
        with tempfile.TemporaryDirectory() as td:
            tmp = pathlib.Path(td)
            harness = tmp / "t.c"
            harness.write_text(r"""
#include "files.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static void put_be64(uint8_t *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32)); put_be32(p + 4, (uint32_t)v);
}

int main(void) {
    gat_audio_info_t info;

    /* 1. WAV (16-bit LE stereo, 48000 Hz, 2 frames = 8 bytes) */
    uint8_t wav[44 + 8];
    memset(wav, 0, sizeof(wav));
    memcpy(wav, "RIFF", 4); put_le32(wav + 4, sizeof(wav) - 8); memcpy(wav + 8, "WAVE", 4);
    memcpy(wav + 12, "fmt ", 4); put_le32(wav + 16, 16);
    put_le16(wav + 20, 1); put_le16(wav + 22, 2); put_le32(wav + 24, 48000);
    put_le32(wav + 28, 48000 * 4); put_le16(wav + 32, 4); put_le16(wav + 34, 16);
    memcpy(wav + 36, "data", 4); put_le32(wav + 40, 8);
    assert(gat_audio_file_parse(wav, sizeof(wav), &info) == 0);
    assert(info.kind == GAT_AUDIO_WAV && info.channels == 2 && info.bits_per_sample == 16);
    assert(fabs(info.sample_rate - 48000.0) < 0.01 && info.frame_count == 2 && !info.is_big_endian && !info.is_float);
    assert(gat_audio_file_parse(wav, sizeof(wav) - 1, &info) == -1);

    /* 2. AIFF (16-bit BE mono, 44100 Hz, 80-bit ext = 0x400E 0xAC44000000000000) */
    uint8_t aiff[12 + 26 + 16 + 4];
    memset(aiff, 0, sizeof(aiff));
    memcpy(aiff, "FORM", 4); put_be32(aiff + 4, sizeof(aiff) - 8); memcpy(aiff + 8, "AIFF", 4);
    memcpy(aiff + 12, "COMM", 4); put_be32(aiff + 16, 18);
    put_be16(aiff + 20, 1); put_be32(aiff + 22, 2); put_be16(aiff + 26, 16);
    put_be16(aiff + 28, 0x400E); put_be64(aiff + 30, 0xAC44000000000000ULL);
    memcpy(aiff + 38, "SSND", 4); put_be32(aiff + 42, 8 + 4);
    assert(gat_audio_file_parse(aiff, sizeof(aiff), &info) == 0);
    assert(info.kind == GAT_AUDIO_AIFF && info.channels == 1 && info.bits_per_sample == 16);
    assert(fabs(info.sample_rate - 44100.0) < 0.01 && info.frame_count == 2 && info.is_big_endian && !info.is_float);

    /* 3. AIFF-C (sowt LE 16-bit mono, 44100 Hz) */
    uint8_t aifc[12 + 30 + 16 + 4];
    memset(aifc, 0, sizeof(aifc));
    memcpy(aifc, "FORM", 4); put_be32(aifc + 4, sizeof(aifc) - 8); memcpy(aifc + 8, "AIFC", 4);
    memcpy(aifc + 12, "COMM", 4); put_be32(aifc + 16, 22);
    put_be16(aifc + 20, 1); put_be32(aifc + 22, 2); put_be16(aifc + 26, 16);
    put_be16(aifc + 28, 0x400E); put_be64(aifc + 30, 0xAC44000000000000ULL);
    memcpy(aifc + 38, "sowt", 4);
    memcpy(aifc + 42, "SSND", 4); put_be32(aifc + 46, 8 + 4);
    assert(gat_audio_file_parse(aifc, sizeof(aifc), &info) == 0);
    assert(info.kind == GAT_AUDIO_AIFC && !info.is_big_endian && !info.is_float && info.frame_count == 2);

    /* 4. CAF (lpcm float32 LE mono, 48000 Hz) */
    uint8_t caf[8 + 12 + 32 + 12 + 4 + 8];
    memset(caf, 0, sizeof(caf));
    memcpy(caf, "caff", 4); put_be16(caf + 4, 1); put_be16(caf + 6, 0);
    memcpy(caf + 8, "desc", 4); put_be64(caf + 12, 32);
    double sr = 48000.0; uint64_t sr_u; memcpy(&sr_u, &sr, 8);
    put_be64(caf + 20, sr_u);
    memcpy(caf + 28, "lpcm", 4);
    put_be32(caf + 32, 3); /* float=1 | LE=2 */
    put_be32(caf + 44, 1); put_be32(caf + 48, 32);
    memcpy(caf + 52, "data", 4); put_be64(caf + 56, 4 + 8);
    assert(gat_audio_file_parse(caf, sizeof(caf), &info) == 0);
    assert(info.kind == GAT_AUDIO_CAF && info.is_float && !info.is_big_endian && info.frame_count == 2);

    /* 5. AU (16-bit BE stereo, 16000 Hz) */
    uint8_t au[24 + 8];
    memset(au, 0, sizeof(au));
    memcpy(au, ".snd", 4); put_be32(au + 4, 24); put_be32(au + 8, 8);
    put_be32(au + 12, 3); put_be32(au + 16, 16000); put_be32(au + 20, 2);
    assert(gat_audio_file_parse(au, sizeof(au), &info) == 0);
    assert(info.kind == GAT_AUDIO_AU && info.is_big_endian && !info.is_float && info.bits_per_sample == 16 && info.frame_count == 2);

    /* Invalid / NULL rejected */
    assert(gat_audio_file_parse(NULL, 100, &info) == -1);
    assert(gat_audio_file_parse("BAD!1234567890", 14, &info) == -1);
    assert(strcmp(gat_audio_kind_name(GAT_AUDIO_UNKNOWN), "unknown") == 0);

    printf("AUDIO_FILES PASSED\n");
    return 0;
}
""")
            bin_path = tmp / "t"
            res = subprocess.run(
                [
                    "cc", "-std=c11", "-O1", "-g", "-Wall", "-Werror", "-Wextra",
                    "-fstack-protector-strong", "-fsanitize=address,undefined",
                    f"-I{HERE / 'AudioToolbox'}",
                    str(HERE / "AudioToolbox/files.c"),
                    str(harness),
                    "-lm", "-o", str(bin_path),
                ],
                capture_output=True, text=True,
            )
            self.assertEqual(res.returncode, 0, res.stderr)
            run = subprocess.run([str(bin_path)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("AUDIO_FILES PASSED", run.stdout)


if __name__ == "__main__":
    unittest.main()
