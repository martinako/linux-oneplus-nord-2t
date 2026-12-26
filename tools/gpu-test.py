#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Draws off-screen with GLES2, checks that every frame is identical and saves the pixels.
Usage: gpu-test.py OUTPUT [seconds]   (LIBGL_ALWAYS_SOFTWARE=1 to compare with the CPU)"""
import ctypes as C, sys, time
egl = C.CDLL("libEGL.so.1"); gl = C.CDLL("libGLESv2.so.2"); P = C.c_void_p
egl.eglGetPlatformDisplay.restype = egl.eglCreateContext.restype = P
egl.eglGetPlatformDisplay.argtypes = [C.c_uint, P, P]
gl.glGetString.restype = C.c_char_p
d = egl.eglGetPlatformDisplay(0x31DD, None, None)          # surfaceless
assert egl.eglInitialize(P(d), None, None), "eglInitialize"
egl.eglBindAPI(0x30A0)
cfg, n = P(), C.c_int()
assert egl.eglChooseConfig(P(d), (C.c_int * 5)(0x3040, 4, 0x3033, 0, 0x3038), C.byref(cfg), 1, C.byref(n)) and n.value
c = egl.eglCreateContext(P(d), cfg, None, (C.c_int * 3)(0x3098, 2, 0x3038)); assert c, "context"
assert egl.eglMakeCurrent(P(d), None, None, P(c)), "makecurrent"
print("renderer:", gl.glGetString(0x1F01).decode(), "|", gl.glGetString(0x1F02).decode())
W, H = 1024, 1024
t, f = C.c_uint(), C.c_uint()
gl.glGenTextures(1, C.byref(t)); gl.glBindTexture(0xDE1, t)
gl.glTexImage2D(0xDE1, 0, 0x1908, W, H, 0, 0x1908, 0x1401, None)
for p in (0x2800, 0x2801): gl.glTexParameteri(0xDE1, p, 0x2600)
gl.glGenFramebuffers(1, C.byref(f)); gl.glBindFramebuffer(0x8D40, f)
gl.glFramebufferTexture2D(0x8D40, 0x8CE0, 0xDE1, t, 0)
assert gl.glCheckFramebufferStatus(0x8D40) == 0x8CD5, "fbo"
def sh(k, src):
    s = gl.glCreateShader(k); b = C.c_char_p(src.encode()); gl.glShaderSource(s, 1, C.byref(b), None); gl.glCompileShader(s)
    ok = C.c_int(); gl.glGetShaderiv(s, 0x8B81, C.byref(ok)); assert ok.value, "shader"; return s
pr = gl.glCreateProgram()
gl.glAttachShader(pr, sh(0x8B31, "attribute vec2 p; varying vec2 v; void main(){ v=p; gl_Position=vec4(p,0.,1.); }"))
gl.glAttachShader(pr, sh(0x8B30, """precision highp float; varying vec2 v;
void main(){ vec2 z=vec2(0.); vec2 c=v*1.4-vec2(.5,0.); float n=0.;
for(int i=0;i<64;i++){ z=vec2(z.x*z.x-z.y*z.y,2.*z.x*z.y)+c; if(dot(z,z)>4.) break; n+=1.; }
gl_FragColor=vec4(n/64., abs(v.x), abs(v.y), 1.); }"""))
gl.glLinkProgram(pr); ok = C.c_int(); gl.glGetProgramiv(pr, 0x8B82, C.byref(ok)); assert ok.value, "link"
gl.glUseProgram(pr); gl.glViewport(0, 0, W, H)
v = (C.c_float * 8)(-.9, -.9, .9, -.9, -.9, .9, .9, .9)
a = gl.glGetAttribLocation(pr, b"p"); gl.glEnableVertexAttribArray(a); gl.glVertexAttribPointer(a, 2, 0x1406, 0, 0, v)
gl.glClearColor.argtypes = [C.c_float] * 4; gl.glClearColor(0., 0., 1., 1.)
b = (C.c_ubyte * (W * H * 4))()
def draw(): gl.glClear(0x4000); gl.glDrawArrays(5, 0, 4)
def read(): gl.glReadPixels(0, 0, W, H, 0x1908, 0x1401, b)
draw(); read(); ref = bytes(b); open(sys.argv[1], "wb").write(ref)
q = 0; bad = 0; t0 = time.time(); s = float(sys.argv[2]) if len(sys.argv) > 2 else 3
while time.time() - t0 < s:
    for _ in range(5): draw()
    read(); q += 5; bad += bytes(b) != ref
print(f"{q/(time.time()-t0):.0f} frames/s, frames that differ from the first: {bad}, GL error: {gl.glGetError()}")
