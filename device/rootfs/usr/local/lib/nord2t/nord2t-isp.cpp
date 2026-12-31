/* SPDX-License-Identifier: MIT */
/*
 * Nord 2T GPU ISP post-processing library for libcamera's DebayerEGL.
 *
 * Runs two GPU passes: a wide separable luma-guided chroma denoise (radius 6
 * horizontal then vertical, on a private temporary FBO), followed by an
 * edge-preserving 5x5 luma denoise, thresholded unsharp sharpening, optional
 * soft highlight compression and optional radial lens-shading compensation.
 * Tuning is read from /run/nord2t/camera-tune.conf (reloaded while a stream
 * is active).
 */
#include "nord2t-isp.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

namespace {

constexpr const char *kTuneFile = "/run/nord2t/camera-tune.conf";

const char *tuneFile()
{
	const char *env = getenv("NORD2T_ISP_TUNE");
	return (env && *env) ? env : kTuneFile;
}

struct Tune {
	bool enable = true;
	float luma = 0.90f;
	float chroma = 1.00f;
	float range = 18.0f;
	float sharpen = 0.50f;
	float sharpenThreshold = 6.0f;
	float tone = 0.0f;
	float lensShading = 0.0f;
	float gainAdaptive = 1.0f;
};

struct GlState {
	EGLContext context = EGL_NO_CONTEXT;
	GLuint program = 0;
	GLuint programChroma = 0;
	GLuint tempTex = 0;
	GLuint tempFbo = 0;
	int tempW = 0;
	int tempH = 0;
	GLint attrVertex = -1;
	GLint attrTex = -1;
	GLint uTex = -1;
	GLint uTexChroma = -1;
	GLint uStep = -1;
	GLint uLuma = -1;
	GLint uChroma = -1;
	GLint uRange = -1;
	GLint uChromaRange = -1;
	GLint uSharpen = -1;
	GLint uSharpenThreshold = -1;
	GLint uTone = -1;
	GLint uLensShading = -1;
	GLint uSwapBlue = -1;
	GLint cTex = -1;
	GLint cStep = -1;
	GLint cRange = -1;
};

GlState gGl;
Tune gTune;
bool gTuneLoaded = false;
uint64_t gTuneIno = 0;
int64_t gTuneSize = -1;
int64_t gTuneMtimeSec = 0;
int64_t gTuneMtimeNsec = 0;

const char *kVertexShader =
	"attribute vec2 vertexIn;\n"
	"attribute vec2 textureIn;\n"
	"varying vec2 textureOut;\n"
	"void main(void) {\n"
	"    gl_Position = vec4(vertexIn, 0.0, 1.0);\n"
	"    textureOut = textureIn;\n"
	"}\n";

const char *kFragmentShader =
	"#ifdef GL_ES\n"
	"precision highp float;\n"
	"#endif\n"
	"varying vec2 textureOut;\n"
	"uniform sampler2D tex;\n"
	"uniform sampler2D tex_chroma;\n"
	"uniform vec2 tex_step;\n"
	"uniform float luma_strength;\n"
	"uniform float chroma_strength;\n"
	"uniform float denoise_range;\n"
	"uniform float chroma_range;\n"
	"uniform float sharpen_amount;\n"
	"uniform float sharpen_threshold;\n"
	"uniform float tone_amount;\n"
	"uniform float lens_shading;\n"
	"uniform float swap_blue;\n"
	"vec3 rgb2ycc(vec3 c) {\n"
	"    float y = dot(c, vec3(0.299, 0.587, 0.114));\n"
	"    float cb = dot(c, vec3(-0.168736, -0.331264, 0.5));\n"
	"    float cr = dot(c, vec3(0.5, -0.418688, -0.081312));\n"
	"    return vec3(y, cb, cr);\n"
	"}\n"
	"vec3 ycc2rgb(vec3 y) {\n"
	"    return vec3(y.x + 1.402 * y.z,\n"
	"                y.x - 0.344136 * y.y - 0.714136 * y.z,\n"
	"                y.x + 1.772 * y.y);\n"
	"}\n"
	"void main(void) {\n"
	"    vec3 center = texture2D(tex, textureOut).rgb * 255.0;\n"
	"    vec3 cycc = rgb2ycc(center);\n"
	"    float sumL = 0.0;\n"
	"    float wsumL = 0.0;\n"
	"    float sumG = 0.0;\n"
	"    float wsumG = 0.0;\n"
	"    for (int dy = -2; dy <= 2; dy++) {\n"
	"        for (int dx = -2; dx <= 2; dx++) {\n"
	"            vec2 uv = textureOut + vec2(float(dx), float(dy)) * tex_step;\n"
	"            vec3 p = texture2D(tex, uv).rgb * 255.0;\n"
	"            vec3 pycc = rgb2ycc(p);\n"
	"            float ax = abs(float(dx));\n"
	"            float ay = abs(float(dy));\n"
	"            float sx = ax < 0.5 ? 1.0 : (ax < 1.5 ? 0.72 : 0.25);\n"
	"            float sy = ay < 0.5 ? 1.0 : (ay < 1.5 ? 0.72 : 0.25);\n"
	"            float spatial = sx * sy;\n"
	"            float dY = pycc.x - cycc.x;\n"
	"            float wl = spatial / (1.0 + (dY * dY) /\n"
	"                                        (denoise_range * denoise_range));\n"
	"            sumL += pycc.x * wl;\n"
	"            wsumL += wl;\n"
	"            sumG += pycc.x * spatial;\n"
	"            wsumG += spatial;\n"
	"        }\n"
	"    }\n"
	"    float sumCb = 0.0;\n"
	"    float sumCr = 0.0;\n"
	"    float wsumC = 0.0;\n"
	"    const float chromaSigma = 3.3;\n"
	"    for (int dy = -6; dy <= 6; dy++) {\n"
	"        vec2 uv = textureOut + vec2(0.0, float(dy)) * tex_step;\n"
	"        vec3 enc = texture2D(tex_chroma, uv).rgb;\n"
	"        float sampleY = enc.r * 255.0;\n"
	"        float sampleCb = enc.g * 255.0 - 128.0;\n"
	"        float sampleCr = enc.b * 255.0 - 128.0;\n"
	"        float fy = float(dy);\n"
	"        float spatial = exp(-(fy * fy) /\n"
	"                            (2.0 * chromaSigma * chromaSigma));\n"
	"        float dY = sampleY - cycc.x;\n"
	"        float w = spatial / (1.0 + (dY * dY) /\n"
	"                                   (chroma_range * chroma_range));\n"
	"        sumCb += sampleCb * w;\n"
	"        sumCr += sampleCr * w;\n"
	"        wsumC += w;\n"
	"    }\n"
	"    float yFilt = sumL / max(wsumL, 1e-5);\n"
	"    float yBlur = sumG / max(wsumG, 1e-5);\n"
	"    vec2 cFilt = vec2(sumCb, sumCr) / max(wsumC, 1e-5);\n"
	"    float yDn = mix(cycc.x, yFilt, luma_strength);\n"
	"    float detail = cycc.x - yBlur;\n"
	"    float edge = max(abs(detail) - sharpen_threshold, 0.0);\n"
	"    float boost = sign(detail) * edge * sharpen_amount;\n"
	"    boost = clamp(boost, -24.0, 24.0);\n"
	"    float yOut = yDn + boost;\n"
	"    vec2 cOut = mix(cycc.yz, cFilt, chroma_strength);\n"
	"    vec3 rgb = clamp(ycc2rgb(vec3(yOut, cOut)) / 255.0, 0.0, 1.0);\n"
	"    if (tone_amount > 0.0) {\n"
	"        const float knee = 0.72;\n"
	"        float y = dot(rgb, vec3(0.299, 0.587, 0.114));\n"
	"        if (y > 1e-4) {\n"
	"            float comp = y;\n"
	"            if (y > knee) {\n"
	"                float t = clamp((y - knee) / (1.0 - knee), 0.0, 1.0);\n"
	"                comp = knee + (1.0 - knee) * t /\n"
	"                       (1.0 + (tone_amount * 2.0) * (1.0 - t));\n"
	"            }\n"
	"            float yTone = mix(y, comp, min(tone_amount * 4.0, 1.0));\n"
	"            rgb *= yTone / y;\n"
	"        }\n"
	"    }\n"
	"    if (lens_shading > 0.0) {\n"
	"        vec2 d = textureOut - vec2(0.5, 0.5);\n"
	"        rgb *= 1.0 + lens_shading * 0.5 * dot(d, d) * 2.0;\n"
	"    }\n"
	"    rgb = clamp(rgb, 0.0, 1.0);\n"
	"    if (swap_blue > 0.5)\n"
	"        rgb = rgb.bgr;\n"
	"    gl_FragColor = vec4(rgb, 1.0);\n"
	"}\n";

const char *kChromaFragmentShader =
	"#ifdef GL_ES\n"
	"precision highp float;\n"
	"#endif\n"
	"varying vec2 textureOut;\n"
	"uniform sampler2D tex;\n"
	"uniform vec2 tex_step;\n"
	"uniform float chroma_range;\n"
	"vec3 rgb2ycc(vec3 c) {\n"
	"    float y = dot(c, vec3(0.299, 0.587, 0.114));\n"
	"    float cb = dot(c, vec3(-0.168736, -0.331264, 0.5));\n"
	"    float cr = dot(c, vec3(0.5, -0.418688, -0.081312));\n"
	"    return vec3(y, cb, cr);\n"
	"}\n"
	"void main(void) {\n"
	"    vec3 center = texture2D(tex, textureOut).rgb * 255.0;\n"
	"    vec3 cycc = rgb2ycc(center);\n"
	"    float sumCb = 0.0;\n"
	"    float sumCr = 0.0;\n"
	"    float wsum = 0.0;\n"
	"    const float sigma = 3.3;\n"
	"    for (int dx = -6; dx <= 6; dx++) {\n"
	"        vec2 uv = textureOut + vec2(float(dx), 0.0) * tex_step;\n"
	"        vec3 pycc = rgb2ycc(texture2D(tex, uv).rgb * 255.0);\n"
	"        float fx = float(dx);\n"
	"        float spatial = exp(-(fx * fx) / (2.0 * sigma * sigma));\n"
	"        float dY = pycc.x - cycc.x;\n"
	"        float w = spatial / (1.0 + (dY * dY) /\n"
	"                                   (chroma_range * chroma_range));\n"
	"        sumCb += pycc.y * w;\n"
	"        sumCr += pycc.z * w;\n"
	"        wsum += w;\n"
	"    }\n"
	"    float cb = sumCb / max(wsum, 1e-5);\n"
	"    float cr = sumCr / max(wsum, 1e-5);\n"
	"    gl_FragColor = vec4(cycc.x / 255.0,\n"
	"                        clamp((cb + 128.0) / 255.0, 0.0, 1.0),\n"
	"                        clamp((cr + 128.0) / 255.0, 0.0, 1.0),\n"
	"                        1.0);\n"
	"}\n";

char *trim(char *s)
{
	while (*s == ' ' || *s == '\t')
		s++;
	char *end = s + strlen(s);
	while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
			   end[-1] == '\r' || end[-1] == '\n'))
		*--end = '\0';
	return s;
}

bool parseFloat(const char *s, float *out)
{
	char *end;
	errno = 0;
	float v = strtof(s, &end);
	if (end == s || errno || *trim(end))
		return false;
	*out = v;
	return true;
}

void pollTune()
{
	struct stat st;

	if (stat(tuneFile(), &st) != 0) {
		if (gTuneLoaded) {
			gTune = Tune();
			gTuneLoaded = false;
		}
		return;
	}
	if (gTuneLoaded &&
	    (uint64_t)st.st_ino == gTuneIno &&
	    (int64_t)st.st_size == gTuneSize &&
	    (int64_t)st.st_mtim.tv_sec == gTuneMtimeSec &&
	    (int64_t)st.st_mtim.tv_nsec == gTuneMtimeNsec)
		return;

	FILE *file = fopen(tuneFile(), "r");
	if (!file)
		return;
	Tune t;
	bool hasDenoiseStrength = false;
	bool hasDenoiseThreshold = false;
	bool hasLuma = false, hasChroma = false, hasRange = false;
	float denoiseStrength = 1.0f;
	float denoiseThreshold = 18.0f;
	char line[1024];
	while (fgets(line, sizeof(line), file)) {
		char *comment = strchr(line, '#');
		if (comment)
			*comment = '\0';
		char *eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		char *key = trim(line);
		char *val = trim(eq + 1);
		if (!*key || !*val)
			continue;
		float f;
		if (!parseFloat(val, &f))
			continue;
		if (!strcmp(key, "isp_enable")) {
			t.enable = f != 0.0f;
		} else if (!strcmp(key, "isp_denoise_luma")) {
			t.luma = f;
			hasLuma = true;
		} else if (!strcmp(key, "isp_denoise_chroma")) {
			t.chroma = f;
			hasChroma = true;
		} else if (!strcmp(key, "isp_denoise_range")) {
			t.range = f;
			hasRange = true;
		} else if (!strcmp(key, "isp_sharpen")) {
			t.sharpen = f;
		} else if (!strcmp(key, "isp_sharpen_threshold")) {
			t.sharpenThreshold = f;
		} else if (!strcmp(key, "isp_tone")) {
			t.tone = f;
		} else if (!strcmp(key, "isp_lens_shading")) {
			t.lensShading = f;
		} else if (!strcmp(key, "isp_gain_adaptive")) {
			t.gainAdaptive = f;
		} else if (!strcmp(key, "denoise_strength")) {
			hasDenoiseStrength = true;
			denoiseStrength = f;
		} else if (!strcmp(key, "denoise_threshold")) {
			hasDenoiseThreshold = true;
			denoiseThreshold = f;
		}
	}
	fclose(file);

	/* Backwards compatibility with the old built-in denoise keys. */
	if (hasDenoiseStrength) {
		if (!hasLuma)
			t.luma = 0.90f * denoiseStrength;
		if (!hasChroma)
			t.chroma = 1.00f * denoiseStrength;
	}
	if (hasDenoiseThreshold && !hasRange)
		t.range = denoiseThreshold;

	t.luma = std::clamp(t.luma, 0.0f, 1.0f);
	t.chroma = std::clamp(t.chroma, 0.0f, 1.0f);
	t.range = std::clamp(t.range, 2.0f, 128.0f);
	t.sharpen = std::clamp(t.sharpen, 0.0f, 1.5f);
	t.sharpenThreshold = std::clamp(t.sharpenThreshold, 0.0f, 64.0f);
	t.tone = std::clamp(t.tone, 0.0f, 1.0f);
	t.lensShading = std::clamp(t.lensShading, 0.0f, 1.0f);
	t.gainAdaptive = std::clamp(t.gainAdaptive, 0.0f, 1.0f);

	gTune = t;
	gTuneLoaded = true;
	gTuneIno = st.st_ino;
	gTuneSize = st.st_size;
	gTuneMtimeSec = st.st_mtim.tv_sec;
	gTuneMtimeNsec = st.st_mtim.tv_nsec;
}

GLuint compileShader(GLenum type, const char *src)
{
	GLuint shader = glCreateShader(type);
	if (!shader)
		return 0;
	glShaderSource(shader, 1, &src, nullptr);
	glCompileShader(shader);
	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[512];
		GLsizei len = 0;
		glGetShaderInfoLog(shader, sizeof(log), &len, log);
		fprintf(stderr, "nord2t-isp: %s shader compile failed: %.*s\n",
			type == GL_VERTEX_SHADER ? "vertex" : "fragment",
			(int)len, log);
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

GLuint buildProgram(const char *fragSrc)
{
	GLuint vs = compileShader(GL_VERTEX_SHADER, kVertexShader);
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragSrc);
	if (!vs || !fs) {
		if (vs)
			glDeleteShader(vs);
		if (fs)
			glDeleteShader(fs);
		return 0;
	}
	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glBindAttribLocation(prog, 0, "vertexIn");
	glBindAttribLocation(prog, 1, "textureIn");
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);
	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[512];
		GLsizei len = 0;
		glGetProgramInfoLog(prog, sizeof(log), &len, log);
		fprintf(stderr, "nord2t-isp: program link failed: %.*s\n",
			(int)len, log);
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}

int initGl()
{
	EGLContext ctx = eglGetCurrentContext();
	if (ctx == EGL_NO_CONTEXT)
		return -ENODEV;
	if (gGl.context == ctx && gGl.program && gGl.programChroma)
		return 0;

	/* Context changed: old GL objects belong to the previous context. */
	gGl = GlState();
	gGl.context = ctx;

	GLuint prog = buildProgram(kFragmentShader);
	if (!prog)
		return -EINVAL;
	GLuint progChroma = buildProgram(kChromaFragmentShader);
	if (!progChroma) {
		glDeleteProgram(prog);
		return -EINVAL;
	}

	gGl.program = prog;
	gGl.programChroma = progChroma;
	gGl.attrVertex = glGetAttribLocation(prog, "vertexIn");
	gGl.attrTex = glGetAttribLocation(prog, "textureIn");
	gGl.uTex = glGetUniformLocation(prog, "tex");
	gGl.uTexChroma = glGetUniformLocation(prog, "tex_chroma");
	gGl.uStep = glGetUniformLocation(prog, "tex_step");
	gGl.uLuma = glGetUniformLocation(prog, "luma_strength");
	gGl.uChroma = glGetUniformLocation(prog, "chroma_strength");
	gGl.uRange = glGetUniformLocation(prog, "denoise_range");
	gGl.uChromaRange = glGetUniformLocation(prog, "chroma_range");
	gGl.uSharpen = glGetUniformLocation(prog, "sharpen_amount");
	gGl.uSharpenThreshold = glGetUniformLocation(prog, "sharpen_threshold");
	gGl.uTone = glGetUniformLocation(prog, "tone_amount");
	gGl.uLensShading = glGetUniformLocation(prog, "lens_shading");
	gGl.uSwapBlue = glGetUniformLocation(prog, "swap_blue");
	gGl.cTex = glGetUniformLocation(progChroma, "tex");
	gGl.cStep = glGetUniformLocation(progChroma, "tex_step");
	gGl.cRange = glGetUniformLocation(progChroma, "chroma_range");
	if (gGl.attrVertex < 0 || gGl.attrTex < 0 || gGl.uTex < 0 ||
	    gGl.uTexChroma < 0 || gGl.uStep < 0 || gGl.uLuma < 0 ||
	    gGl.uChroma < 0 || gGl.uRange < 0 || gGl.uChromaRange < 0 ||
	    gGl.uSharpen < 0 || gGl.uSharpenThreshold < 0 || gGl.uTone < 0 ||
	    gGl.uLensShading < 0 || gGl.uSwapBlue < 0 ||
	    gGl.cTex < 0 || gGl.cStep < 0 || gGl.cRange < 0) {
		fprintf(stderr, "nord2t-isp: missing shader location\n");
		glDeleteProgram(progChroma);
		glDeleteProgram(prog);
		gGl = GlState();
		return -EINVAL;
	}

	fprintf(stderr, "nord2t-isp: GPU ISP initialized\n");
	return 0;
}

int ensureTemp(int width, int height)
{
	if (gGl.tempTex && gGl.tempW == width && gGl.tempH == height)
		return 0;
	if (gGl.tempFbo) {
		glDeleteFramebuffers(1, &gGl.tempFbo);
		gGl.tempFbo = 0;
	}
	if (gGl.tempTex) {
		glDeleteTextures(1, &gGl.tempTex);
		gGl.tempTex = 0;
	}
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
		     GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	GLuint fbo = 0;
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			       GL_TEXTURE_2D, tex, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		fprintf(stderr, "nord2t-isp: temp framebuffer incomplete\n");
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDeleteFramebuffers(1, &fbo);
		glDeleteTextures(1, &tex);
		return -EIO;
	}
	gGl.tempTex = tex;
	gGl.tempFbo = fbo;
	gGl.tempW = width;
	gGl.tempH = height;
	return 0;
}

void drawFullscreen()
{
	static const GLfloat vcoordinates[4][2] = {
		{ -1.0f, -1.0f },
		{ -1.0f, +1.0f },
		{ +1.0f, +1.0f },
		{ +1.0f, -1.0f },
	};
	static const GLfloat tcoordinates[4][2] = {
		{ 0.0f, 0.0f },
		{ 0.0f, 1.0f },
		{ 1.0f, 1.0f },
		{ 1.0f, 0.0f },
	};

	glEnableVertexAttribArray(gGl.attrVertex);
	glVertexAttribPointer(gGl.attrVertex, 2, GL_FLOAT, GL_FALSE,
			      2 * sizeof(GLfloat), vcoordinates);
	glEnableVertexAttribArray(gGl.attrTex);
	glVertexAttribPointer(gGl.attrTex, 2, GL_FLOAT, GL_FALSE,
			      2 * sizeof(GLfloat), tcoordinates);
	glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

} /* namespace */

extern "C" int nord2t_isp_process(unsigned int input_texture,
				  const struct nord2t_isp_input *in)
{
	if (!in || in->struct_size < sizeof(*in) ||
	    in->abi_version != NORD2T_ISP_ABI_VERSION)
		return -EINVAL;
	if (!in->width || !in->height)
		return -EINVAL;

	pollTune();
	if (!gTune.enable)
		return 1;

	int ret = initGl();
	if (ret)
		return ret;

	/* Caller must have made an output FBO current. */
	GLint fbo = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
	if (!fbo)
		return -ENODEV;

	ret = ensureTemp(in->width, in->height);
	if (ret)
		return ret;

	GLint oldViewport[4];
	glGetIntegerv(GL_VIEWPORT, oldViewport);

	float gain = std::clamp(in->analogue_gain, 1.0f, 64.0f);
	float norm = std::clamp(std::log2(gain) / 6.0f, 0.0f, 1.0f);
	float denoiseScale = 1.0f +
		gTune.gainAdaptive * (0.55f * norm - 0.25f);
	float luma = std::clamp(gTune.luma * denoiseScale, 0.0f, 1.0f);
	/* Keep the wide chroma denoise near full strength even at low gain. */
	float chromaScale = 1.0f +
		gTune.gainAdaptive * (0.15f * norm - 0.05f);
	float chroma = std::clamp(gTune.chroma * chromaScale, 0.0f, 1.0f);
	float range = gTune.range * (0.8f + 0.5f * norm);
	float chromaRange = std::max(range * 2.5f, 32.0f);
	float texStep[2] = { 1.0f / in->width, 1.0f / in->height };

	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_CULL_FACE);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, input_texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	/* Pass 1: horizontal luma-guided chroma denoise into the temp FBO. */
	glBindFramebuffer(GL_FRAMEBUFFER, gGl.tempFbo);
	glViewport(0, 0, in->width, in->height);
	glUseProgram(gGl.programChroma);
	glUniform1i(gGl.cTex, 0);
	glUniform2fv(gGl.cStep, 1, texStep);
	glUniform1f(gGl.cRange, chromaRange);
	drawFullscreen();

	/* Pass 2: vertical chroma + luma denoise/sharpen/tone to caller FBO. */
	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
	glViewport(0, 0, in->width, in->height);
	glUseProgram(gGl.program);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, gGl.tempTex);
	glUniform1i(gGl.uTexChroma, 1);
	glActiveTexture(GL_TEXTURE0);
	glUniform1i(gGl.uTex, 0);
	glUniform2fv(gGl.uStep, 1, texStep);
	glUniform1f(gGl.uLuma, luma);
	glUniform1f(gGl.uChroma, chroma);
	glUniform1f(gGl.uRange, range);
	glUniform1f(gGl.uChromaRange, chromaRange);
	glUniform1f(gGl.uSharpen, gTune.sharpen);
	glUniform1f(gGl.uSharpenThreshold, gTune.sharpenThreshold);
	glUniform1f(gGl.uTone, gTune.tone);
	glUniform1f(gGl.uLensShading, gTune.lensShading);
	glUniform1f(gGl.uSwapBlue, in->swap_blue ? 1.0f : 0.0f);
	drawFullscreen();
	glActiveTexture(GL_TEXTURE0);

	GLenum err = glGetError();
	glViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
	if (err != GL_NO_ERROR) {
		fprintf(stderr, "nord2t-isp: GL error 0x%x\n", err);
		return -EIO;
	}
	return 0;
}

extern "C" void nord2t_isp_shutdown(void)
{
	EGLContext ctx = eglGetCurrentContext();
	if (ctx != EGL_NO_CONTEXT && ctx == gGl.context) {
		if (gGl.program)
			glDeleteProgram(gGl.program);
		if (gGl.programChroma)
			glDeleteProgram(gGl.programChroma);
		if (gGl.tempFbo)
			glDeleteFramebuffers(1, &gGl.tempFbo);
		if (gGl.tempTex)
			glDeleteTextures(1, &gGl.tempTex);
	}
	gGl = GlState();
}
