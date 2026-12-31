/* SPDX-License-Identifier: MIT */
/*
 * Nord 2T GPU ISP library ABI.
 *
 * libcamera's DebayerEGL hook loads this library at runtime, makes its EGL
 * context current and calls nord2t_isp_process() after the debayer pass.  The
 * library renders the final post-processed image into the currently bound
 * framebuffer using its own GLES2 shader program.
 */
#ifndef NORD2T_ISP_H
#define NORD2T_ISP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NORD2T_ISP_ABI_VERSION 1U

struct nord2t_isp_input {
	uint32_t abi_version;
	uint32_t struct_size;
	uint32_t width;
	uint32_t height;
	uint32_t frame;
	uint32_t swap_blue;
	float analogue_gain;
	float exposure_us;
};

/*
 * Process one frame on the current EGL/GLES2 context.
 *
 * input_texture is a GL_RGBA texture with canonical RGB in .rgb; the caller
 * has already attached the output buffer to the currently bound framebuffer
 * and set the viewport to width x height.
 *
 * Returns 0 when the frame was written, 1 when the ISP is disabled by tuning
 * (caller should fall back to libcamera's built-in pass), or a negative errno
 * on a fatal error.
 */
int nord2t_isp_process(unsigned int input_texture,
		       const struct nord2t_isp_input *in);

/* Release GL objects if the current context is the one used by the library. */
void nord2t_isp_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* NORD2T_ISP_H */
