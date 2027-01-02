import os
import subprocess
import tempfile
import unittest

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONVERT_C = os.path.join(REPO_ROOT, "AudioToolbox", "convert.c")

HARNESS_C = r"""
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "convert.h"

static int near_d(double a, double b, double eps) {
    return fabs(a - b) <= eps;
}

static void test_s16_le_f32_roundtrip(void) {
    const int16_t src[5] = {0, 16384, -16384, 32767, -32768};
    float fbuf[5] = {0};
    int16_t rt[5] = {0};
    at_pcm_desc_t s_desc = {48000.0, 1, AT_FMT_S16, 0};
    at_pcm_desc_t f_desc = {48000.0, 1, AT_FMT_F32, 0};
    size_t out_n = 0;

    assert(at_pcm_convert(&s_desc, src, 5, &f_desc, fbuf, 5, &out_n) == AT_CONVERT_OK);
    assert(out_n == 5);
    assert(near_d(fbuf[0], 0.0, 1e-6));
    assert(near_d(fbuf[1], 0.5, 1e-6));
    assert(near_d(fbuf[2], -0.5, 1e-6));
    assert(near_d(fbuf[3], 32767.0 / 32768.0, 1e-6));
    assert(near_d(fbuf[4], -1.0, 1e-6));

    assert(at_pcm_convert(&f_desc, fbuf, 5, &s_desc, rt, 5, &out_n) == AT_CONVERT_OK);
    assert(out_n == 5);
    for (int i = 0; i < 5; ++i) {
        assert(rt[i] == src[i]);
    }
}

static void test_s24_and_endian_swap(void) {
    const uint8_t src[9] = {
        0x00, 0x00, 0x40, /* +4194304 = +0.5 */
        0x00, 0x00, 0xC0, /* -4194304 = -0.5 */
        0x00, 0x00, 0x00  /* 0 */
    };
    uint8_t dst_be[6] = {0};
    at_pcm_desc_t s_le = {44100.0, 1, AT_FMT_S24, 0};
    at_pcm_desc_t d_be = {44100.0, 1, AT_FMT_S16, 1};
    size_t out_n = 0;

    assert(at_pcm_convert(&s_le, src, 3, &d_be, dst_be, 3, &out_n) == AT_CONVERT_OK);
    assert(out_n == 3);
    /* +16384 = 0x4000, -16384 = 0xC000, 0 = 0x0000 in BE */
    assert(dst_be[0] == 0x40 && dst_be[1] == 0x00);
    assert(dst_be[2] == 0xC0 && dst_be[3] == 0x00);
    assert(dst_be[4] == 0x00 && dst_be[5] == 0x00);
}

static void test_s8_u8_s32_f64_clamping(void) {
    const double src[3] = {-1.5, 0.0, 1.5};
    at_pcm_desc_t f64_desc = {48000.0, 1, AT_FMT_F64, 0};
    at_pcm_desc_t s8_desc = {48000.0, 1, AT_FMT_S8, 0};
    at_pcm_desc_t u8_desc = {48000.0, 1, AT_FMT_U8, 0};
    at_pcm_desc_t s32_desc = {48000.0, 1, AT_FMT_S32, 0};
    size_t out_n = 0;

    int8_t s8[3] = {0};
    assert(at_pcm_convert(&f64_desc, src, 3, &s8_desc, s8, 3, &out_n) == AT_CONVERT_OK);
    assert(s8[0] == -128 && s8[1] == 0 && s8[2] == 127);

    uint8_t u8[3] = {0};
    assert(at_pcm_convert(&f64_desc, src, 3, &u8_desc, u8, 3, &out_n) == AT_CONVERT_OK);
    assert(u8[0] == 0 && u8[1] == 128 && u8[2] == 255);

    int32_t s32[3] = {0};
    assert(at_pcm_convert(&f64_desc, src, 3, &s32_desc, s32, 3, &out_n) == AT_CONVERT_OK);
    assert(s32[0] == INT32_MIN && s32[1] == 0 && s32[2] == INT32_MAX);
}

static void test_mono_stereo(void) {
    const float mono[2] = {0.25f, -0.75f};
    float stereo[4] = {0};
    at_pcm_desc_t m_desc = {48000.0, 1, AT_FMT_F32, 0};
    at_pcm_desc_t st_desc = {48000.0, 2, AT_FMT_F32, 0};
    size_t out_n = 0;

    assert(at_pcm_convert(&m_desc, mono, 2, &st_desc, stereo, 2, &out_n) == AT_CONVERT_OK);
    assert(out_n == 2);
    assert(near_d(stereo[0], 0.25, 1e-6) && near_d(stereo[1], 0.25, 1e-6));
    assert(near_d(stereo[2], -0.75, 1e-6) && near_d(stereo[3], -0.75, 1e-6));

    const float st_in[4] = {1.0f, -1.0f, 0.5f, 0.25f};
    float m_out[2] = {0};
    assert(at_pcm_convert(&st_desc, st_in, 2, &m_desc, m_out, 2, &out_n) == AT_CONVERT_OK);
    assert(out_n == 2);
    assert(near_d(m_out[0], 0.0, 1e-6));
    assert(near_d(m_out[1], 0.375, 1e-6));
}

static void test_linear_resample_and_errors(void) {
    const float src[2] = {0.0f, 1.0f};
    float dst[4] = {0};
    at_pcm_desc_t s_desc = {24000.0, 1, AT_FMT_F32, 0};
    at_pcm_desc_t d_desc = {48000.0, 1, AT_FMT_F32, 0};
    size_t out_n = 0;

    assert(at_pcm_output_frames(&s_desc, &d_desc, 2) == 4);
    assert(at_pcm_convert(&s_desc, src, 2, &d_desc, dst, 4, &out_n) == AT_CONVERT_OK);
    assert(out_n == 4);
    assert(near_d(dst[0], 0.0, 1e-6));
    assert(near_d(dst[1], 0.5, 1e-6));
    assert(near_d(dst[2], 1.0, 1e-6));
    assert(near_d(dst[3], 1.0, 1e-6));

    assert(at_pcm_convert(&s_desc, src, 2, &d_desc, dst, 2, &out_n) == AT_CONVERT_ERR_SMALL_BUF);

    at_pcm_desc_t bad = {0.0, 1, AT_FMT_F32, 0};
    assert(at_pcm_convert(&bad, src, 2, &d_desc, dst, 4, &out_n) == AT_CONVERT_ERR_INVALID);
    assert(at_pcm_convert(&s_desc, NULL, 2, &d_desc, dst, 4, &out_n) == AT_CONVERT_ERR_INVALID);
    assert(at_pcm_convert(&s_desc, src, 0, &d_desc, NULL, 0, &out_n) == AT_CONVERT_OK);
    assert(out_n == 0);
}

int main(void) {
    test_s16_le_f32_roundtrip();
    test_s24_and_endian_swap();
    test_s8_u8_s32_f64_clamping();
    test_mono_stereo();
    test_linear_resample_and_errors();
    printf("convert_test PASSED\n");
    return 0;
}
"""


class AudioConvertTest(unittest.TestCase):
    def test_convert_with_sanitizers(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            harness_c = os.path.join(tmpdir, "harness.c")
            bin_path = os.path.join(tmpdir, "convert_test_bin")
            with open(harness_c, "w", encoding="utf-8") as f:
                f.write(HARNESS_C)
            cmd = [
                "cc",
                "-std=c11",
                "-O2",
                "-Wall",
                "-Werror",
                "-Wextra",
                "-fstack-protector-strong",
                "-fsanitize=address,undefined",
                "-I",
                os.path.join(REPO_ROOT, "AudioToolbox"),
                CONVERT_C,
                harness_c,
                "-o",
                bin_path,
                "-lm",
            ]
            comp = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(comp.returncode, 0, f"compile failed:\n{comp.stderr}")
            run = subprocess.run([bin_path], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, f"run failed:\n{run.stdout}\n{run.stderr}")
            self.assertIn("convert_test PASSED", run.stdout)


if __name__ == "__main__":
    unittest.main()
