#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "masl_gl.hpp"
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#if defined(__APPLE__)
  #define GL_SILENCE_DEPRECATION
  #include <OpenGL/gl3.h>
#elif defined(__linux__)
  #define GL_GLEXT_PROTOTYPES
  #include <GL/gl.h>
  #include <GL/glext.h>
#elif defined(_WIN32)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <GL/gl.h>
  #include <cstddef>

  typedef char GLchar;
  typedef ptrdiff_t GLsizeiptr;

  #define GL_ARRAY_BUFFER 0x8892
  #define GL_TEXTURE_BUFFER 0x8C2A
  #define GL_STREAM_DRAW 0x88E0
  #define GL_RGBA32F 0x8814
  #define GL_R8 0x8229
  #define GL_RED 0x1903
  #define GL_FRAGMENT_SHADER 0x8B30
  #define GL_VERTEX_SHADER 0x8B31
  #define GL_FRAMEBUFFER 0x8D40
  #define GL_COLOR_ATTACHMENT0 0x8CE0
  #define GL_CLAMP_TO_EDGE 0x812F
  #define GL_LINEAR_MIPMAP_LINEAR 0x2703
  #define GL_TEXTURE0 0x84C0
  #define GL_TEXTURE1 0x84C1
  #define GL_TEXTURE2 0x84C2
  #define GL_TEXTURE3 0x84C3

  #define MASL_GL_FUNCS(X) \
    X(void, glGenVertexArrays, (GLsizei n, GLuint* arrays)) \
    X(void, glDeleteVertexArrays, (GLsizei n, const GLuint* arrays)) \
    X(void, glBindVertexArray, (GLuint array)) \
    X(void, glGenBuffers, (GLsizei n, GLuint* buffers)) \
    X(void, glDeleteBuffers, (GLsizei n, const GLuint* buffers)) \
    X(void, glBindBuffer, (GLenum target, GLuint buffer)) \
    X(void, glBufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage)) \
    X(void, glTexBuffer, (GLenum target, GLenum internalformat, GLuint buffer)) \
    X(GLuint, glCreateShader, (GLenum type)) \
    X(void, glShaderSource, (GLuint shader, GLsizei count, const GLchar* const* str, const GLint* len)) \
    X(void, glCompileShader, (GLuint shader)) \
    X(void, glDeleteShader, (GLuint shader)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint program, GLuint shader)) \
    X(void, glLinkProgram, (GLuint program)) \
    X(void, glUseProgram, (GLuint program)) \
    X(void, glDeleteProgram, (GLuint program)) \
    X(GLint, glGetUniformLocation, (GLuint program, const GLchar* name)) \
    X(void, glUniform1i, (GLint loc, GLint v0)) \
    X(void, glUniform1f, (GLint loc, GLfloat v0)) \
    X(void, glUniform2f, (GLint loc, GLfloat v0, GLfloat v1)) \
    X(void, glUniform4f, (GLint loc, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3)) \
    X(void, glUniform4fv, (GLint loc, GLsizei count, const GLfloat* value)) \
    X(void, glGenFramebuffers, (GLsizei n, GLuint* framebuffers)) \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* framebuffers)) \
    X(void, glBindFramebuffer, (GLenum target, GLuint framebuffer)) \
    X(void, glFramebufferTexture2D, (GLenum target, GLenum att, GLenum textarget, GLuint tex, GLint level)) \
    X(void, glActiveTexture, (GLenum texture)) \
    X(void, glBlendFuncSeparate, (GLenum sRGB, GLenum dRGB, GLenum sA, GLenum dA)) \
    X(void, glDrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, GLsizei instancecount)) \
    X(void, glGenerateMipmap, (GLenum target))

  #define DECL_GL(ret, name, args) typedef ret (APIENTRY *PFN_##name) args; static PFN_##name name = nullptr;
  MASL_GL_FUNCS(DECL_GL)
  #undef DECL_GL

  static void masl_load_win32_gl() {
      if (glCreateProgram) return;
      #define LOAD_GL(ret, name, args) name = reinterpret_cast<PFN_##name>(wglGetProcAddress(#name));
      MASL_GL_FUNCS(LOAD_GL)
      #undef LOAD_GL
  }
#endif

namespace masl {

namespace {

constexpr uint8_t kFallbackFont8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00}, {0x6C,0xFE,0x6C,0x6C,0xFE,0x6C,0x00,0x00},
    {0x18,0x7E,0xC0,0x7C,0x06,0xFC,0x18,0x00}, {0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, {0x06,0x0C,0x18,0x30,0x60,0xC0,0x00,0x00},
    {0x7C,0xC6,0xCE,0xD6,0xE6,0xC6,0x7C,0x00}, {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x7C,0xC6,0x06,0x1C,0x70,0xC6,0xFE,0x00}, {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00}, {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00}, {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00}, {0x38,0x6C,0xC6,0xC6,0xFE,0xC6,0xC6,0x00},
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00},
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06},
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, {0x7C,0xC6,0xE0,0x78,0x0E,0xC6,0x7C,0x00},
    {0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
    {0xC6,0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
    {0xC6,0x6C,0x38,0x38,0x38,0x6C,0xC6,0x00}, {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
    {0xFE,0xC6,0x8C,0x18,0x32,0x66,0xFE,0x00}, {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x00,0x00}, {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
    {0x38,0x6C,0x60,0xF0,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0xF8},
    {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
    {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, {0x00,0x00,0xEC,0xFE,0xD6,0xC6,0xC6,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
    {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
    {0x30,0x30,0x7C,0x30,0x30,0x34,0x18,0x00}, {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
    {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, {0x00,0x00,0xC6,0xC6,0xD6,0xFE,0x6C,0x00},
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0xFC},
    {0x00,0x00,0xFE,0x8C,0x18,0x32,0xFE,0x00}, {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

const char* kFullScreenVS = R"GLSL(
#version 330 core
out vec2 vUV;
void main() {
    vec2 pos = vec2((gl_VertexID & 1) * 2.0 - 1.0,
                    (gl_VertexID & 2)       - 1.0);
    vUV = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)GLSL";

const char* kSdfPrimVS = R"GLSL(
#version 330 core
uniform samplerBuffer uCommands;
uniform int           uBaseInstance;
uniform vec2          uResolution;
uniform vec4          uCamRow0;
uniform vec4          uCamRow1;

flat out uint  vType;
flat out uint  vFlags;
flat out vec4  vFillCol;
flat out vec4  vStrokeCol;
flat out vec4  vGeom;
flat out vec4  vParams;
out vec2       vLocalPos;
out vec2       vUV;
out float      vPixelScale;
flat out float vFeather;

vec4 unpack_rgba8(uint c) {
    return vec4(float((c >>  0u) & 255u),
                float((c >>  8u) & 255u),
                float((c >> 16u) & 255u),
                float((c >> 24u) & 255u)) / 255.0;
}

vec2 apply_affine(vec4 r0, vec4 r1, vec2 p) {
    return vec2(r0.x * p.x + r0.y * p.y + r0.z,
                r1.x * p.x + r1.y * p.y + r1.z);
}

void main() {
    int base = (gl_InstanceID + uBaseInstance) * 5;
    vec4 t0 = texelFetch(uCommands, base + 0);
    vec4 t1 = texelFetch(uCommands, base + 1);
    vec4 t2 = texelFetch(uCommands, base + 2);
    vec4 t3 = texelFetch(uCommands, base + 3);
    vec4 t4 = texelFetch(uCommands, base + 4);

    vType      = floatBitsToUint(t0.x);
    vFlags     = floatBitsToUint(t0.y);
    vFillCol   = unpack_rgba8(floatBitsToUint(t0.z));
    vStrokeCol = unpack_rgba8(floatBitsToUint(t0.w));
    vGeom      = t3;
    vParams    = t4;
    vFeather   = max(t2.w, 0.0);

    float fpad = (vFeather > 1.05) ? (vFeather * 0.55) : 1.0;
    float pad  = t4.y * 0.5 + fpad + 3.0;
    vec2 bmin, bmax;
    if (vType == 1u || vType == 2u) {
        bmin = t3.xy - vec2(pad);
        bmax = t3.xy + t3.zw + vec2(pad);
    } else if (vType == 3u) {
        bmin = t3.xy - vec2(t3.z + pad);
        bmax = t3.xy + vec2(t3.z + pad);
    } else if (vType == 5u || vType == 6u) {
        bmin = t3.xy;
        bmax = t3.xy + t3.zw;
    } else if (vType == 7u) {
        bmin = t3.xy - vec2(pad);
        bmax = t3.zw + vec2(pad);
    } else {
        bmin = min(t3.xy, t3.zw) - vec2(pad);
        bmax = max(t3.xy, t3.zw) + vec2(pad);
    }

    vec2 corner = vec2((gl_VertexID & 1) != 0 ? bmax.x : bmin.x,
                       (gl_VertexID & 2) != 0 ? bmax.y : bmin.y);
    vLocalPos = corner;
    vUV = vec2((gl_VertexID & 1) != 0 ? t4.z : t4.x,
               (gl_VertexID & 2) != 0 ? t4.w : t4.y);

    vec4 rigR0 = vec4(t1.x, t1.z, t2.x, 0.0);
    vec4 rigR1 = vec4(t1.y, t1.w, t2.y, 0.0);
    vec2 world = apply_affine(rigR0, rigR1, corner);
    vec2 screen = ((vFlags & 4u) != 0u) ? world : apply_affine(uCamRow0, uCamRow1, world);

    float sx = length(vec2(rigR0.x, rigR1.x)) * (((vFlags & 4u) != 0u) ? 1.0 : uCamRow0.x);
    vPixelScale = max(sx, 0.001);

    vec2 ndc = vec2((screen.x / uResolution.x) * 2.0 - 1.0,
                    1.0 - (screen.y / uResolution.y) * 2.0);
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)GLSL";

const char* kSdfPrimFS = R"GLSL(
#version 330 core
uniform sampler2D     uFontAtlas;
uniform int           uFontIsSdf;
uniform sampler2D     uBlitTex;
uniform samplerBuffer uPathSegs;

flat in uint  vType;
flat in uint  vFlags;
flat in vec4  vFillCol;
flat in vec4  vStrokeCol;
flat in vec4  vGeom;
flat in vec4  vParams;
in vec2       vLocalPos;
in vec2       vUV;
in float      vPixelScale;
flat in float vFeather;

out vec4 oColor;

float sd_rounded_box(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + vec2(r);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float sd_segment(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-6), 0.0, 1.0);
    return length(pa - ba * h);
}

float sd_bezier(vec2 pos, vec2 A, vec2 B, vec2 C) {
    vec2 a = B - A;
    vec2 b = A - 2.0 * B + C;
    vec2 c = a * 2.0;
    vec2 d = A - pos;
    float bb = dot(b, b);
    if (bb < 1e-6) {
        return sd_segment(pos, A, C);
    }
    float kk = 1.0 / bb;
    float kx = kk * dot(a, b);
    float ky = kk * (2.0 * dot(a, a) + dot(d, b)) / 3.0;
    float kz = kk * dot(d, a);
    float res = 0.0;
    float p = ky - kx * kx;
    float p3 = p * p * p;
    float q = kx * (2.0 * kx * kx - 3.0 * ky) + kz;
    float h = q * q + 4.0 * p3;
    if (h >= 0.0) {
        h = sqrt(h);
        vec2 x = (vec2(h, -h) - q) / 2.0;
        vec2 uv = sign(x) * pow(abs(x), vec2(1.0 / 3.0));
        float t = clamp(uv.x + uv.y - kx, 0.0, 1.0);
        vec2 qv = d + (c + b * t) * t;
        res = dot(qv, qv);
    } else {
        float z = sqrt(-p);
        float v = acos(clamp(q / (p * z * 2.0), -1.0, 1.0)) / 3.0;
        float m = cos(v);
        float n = sin(v) * 1.732050808;
        vec3 t = clamp(vec3(m + m, -n - m, n - m) * z - kx, 0.0, 1.0);
        vec2 qx = d + (c + b * t.x) * t.x;
        vec2 qy = d + (c + b * t.y) * t.y;
        res = min(dot(qx, qx), dot(qy, qy));
    }
    return sqrt(res);
}

int wind_line(vec2 a, vec2 b, vec2 p) {
    if (a.y <= p.y) {
        if (b.y > p.y && ((b.x - a.x) * (p.y - a.y) - (p.x - a.x) * (b.y - a.y)) > 0.0) return 1;
    } else {
        if (b.y <= p.y && ((b.x - a.x) * (p.y - a.y) - (p.x - a.x) * (b.y - a.y)) < 0.0) return -1;
    }
    return 0;
}

void main() {
    if (vType == 5u) {
        float sampleVal = texture(uFontAtlas, vUV).r;
        float alpha = sampleVal;
        if (uFontIsSdf != 0) {
            float w = clamp(fwidth(sampleVal) * 0.55, 0.001, 0.42);
            alpha = smoothstep(0.5 - w, 0.5 + w, sampleVal);
        }
        if (alpha <= 0.01) discard;
        oColor = vec4(vFillCol.rgb, vFillCol.a * alpha);
        return;
    }

    if (vType == 6u) {
        vec4 texel = texture(uBlitTex, vUV) * vFillCol;
        if (texel.a <= 0.001) discard;
        oColor = texel;
        return;
    }

    float d = 1e5;
    if (vType == 1u || vType == 2u) {
        vec2 halfSize = vGeom.zw * 0.5;
        vec2 center   = vGeom.xy + halfSize;
        float r = (vType == 2u) ? min(vParams.x, min(halfSize.x, halfSize.y)) : 0.0;
        d = sd_rounded_box(vLocalPos - center, halfSize, r);
    } else if (vType == 3u) {
        d = length(vLocalPos - vGeom.xy) - vGeom.z;
    } else if (vType == 4u) {
        d = sd_segment(vLocalPos, vGeom.xy, vGeom.zw) - vParams.y * 0.5;
    } else if (vType == 7u) {
        int segStart = int(vParams.x + 0.5);
        int segCount = int(vParams.z + 0.5);
        int wn = 0;
        for (int i = 0; i < segCount; ++i) {
            int idx = (segStart + i) * 2;
            vec4 s0 = texelFetch(uPathSegs, idx + 0);
            vec4 s1 = texelFetch(uPathSegs, idx + 1);
            vec2 p0 = s0.xy;
            vec2 p1 = s0.zw;
            vec2 p2 = s1.xy;
            if (s1.z > 0.5) {
                d = min(d, sd_bezier(vLocalPos, p0, p1, p2));
                if ((vFlags & 1u) != 0u) {
                    vec2 prev = p0;
                    for (int k = 1; k <= 8; ++k) {
                        float t = float(k) * 0.125;
                        float mt = 1.0 - t;
                        vec2 curr = mt * mt * p0 + 2.0 * mt * t * p1 + t * t * p2;
                        wn += wind_line(prev, curr, vLocalPos);
                        prev = curr;
                    }
                }
            } else {
                d = min(d, sd_segment(vLocalPos, p0, p2));
                if ((vFlags & 1u) != 0u) {
                    wn += wind_line(p0, p2, vLocalPos);
                }
            }
        }
        if ((vFlags & 1u) != 0u && wn != 0) {
            d = -d;
        }
    }

    float aa = (vFeather > 1.05) ? vFeather : (1.0 / vPixelScale);

    if ((vFlags & 8u) != 0u && (vType == 1u || vType == 2u)) {
        float gt = clamp((vLocalPos.y - vGeom.y) / max(vGeom.w, 1e-4), 0.0, 1.0);
        vec4 gCol = mix(vFillCol, vStrokeCol, gt);
        float fillAlpha = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
        vec4 outG = vec4(gCol.rgb, gCol.a * fillAlpha);
        if (outG.a <= 0.001) discard;
        oColor = outG;
        return;
    }

    vec4 col = vec4(0.0);

    if ((vFlags & 1u) != 0u) {
        float fillAlpha = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
        col = vec4(vFillCol.rgb, vFillCol.a * fillAlpha);
    }

    if ((vFlags & 2u) != 0u) {
        float halfW = (vType == 4u) ? 0.0 : (vParams.y * 0.5);
        float sdStroke = (vType == 4u) ? d : (abs(d) - halfW);
        float strokeAlpha = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, sdStroke);
        vec4 sCol = vec4(vStrokeCol.rgb, vStrokeCol.a * strokeAlpha);
        col.rgb = mix(col.rgb, sCol.rgb, sCol.a);
        col.a   = max(col.a, sCol.a);
    }

    if (col.a <= 0.001) discard;
    oColor = col;
}
)GLSL";

const char* kBlendFS = R"GLSL(
#version 330 core
uniform sampler2D uDst;
uniform sampler2D uSrc;
uniform int       uBlendMode;
uniform float     uOpacity;
in vec2 vUV;
out vec4 oColor;

void main() {
    vec4 dst = texture(uDst, vUV);
    vec4 src = texture(uSrc, vUV);
    float a  = src.a * uOpacity;

    vec3 blended = src.rgb;
    if (uBlendMode == 1)      blended = dst.rgb * src.rgb;
    else if (uBlendMode == 2) blended = 1.0 - (1.0 - dst.rgb) * (1.0 - src.rgb);
    else if (uBlendMode == 3) blended = mix(2.0 * dst.rgb * src.rgb,
                                            1.0 - 2.0 * (1.0 - dst.rgb) * (1.0 - src.rgb),
                                            step(0.5, dst.rgb));
    else if (uBlendMode == 4) { oColor = vec4(dst.rgb, dst.a * a); return; }
    else if (uBlendMode == 5) { oColor = vec4(dst.rgb, dst.a * (1.0 - a)); return; }

    vec3 outRgb = mix(dst.rgb, blended, a);
    float outA  = a + dst.a * (1.0 - a);
    oColor = vec4(outRgb, outA);
}
)GLSL";

const char* kPostFS = R"GLSL(
#version 330 core
uniform sampler2D uTex;
uniform vec2      uResolution;
uniform int       uOp;
uniform vec4      uColor;
uniform vec4      uParams;
in vec2 vUV;
out vec4 oColor;

float hash13(vec3 p3) {
    p3 = fract(p3 * 0.1031);
    p3 += dot(p3, p3.zyx + 31.32);
    return fract((p3.x + p3.y) * p3.z);
}

void main() {
    vec4 col = texture(uTex, vUV);
    if (uOp == 1) {
        float n = hash13(vec3(gl_FragCoord.xy, uParams.y)) - 0.5;
        col.rgb += n * uParams.x;
    } else if (uOp == 2) {
        float levels = max(2.0, uParams.x);
        col.rgb = floor(col.rgb * levels + 0.5) / levels;
    } else if (uOp == 3) {
        float luma = dot(col.rgb, vec3(0.299, 0.587, 0.114));
        float soft = max(0.001, uParams.y);
        col.rgb = vec3(smoothstep(uParams.x - soft, uParams.x + soft, luma));
    } else if (uOp == 4) {
        vec2 off = uParams.xy / uResolution;
        col.r = texture(uTex, vUV + off).r;
        col.b = texture(uTex, vUV - off).b;
    } else if (uOp == 5) {
        vec2 texel = (uParams.x * 0.5) / uResolution;
        vec4 sum = vec4(0.0);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                sum += texture(uTex, vUV + vec2(x, y) * texel);
        col = sum / 9.0;
    } else if (uOp == 6) {
        float curAspect = uResolution.x / max(uResolution.y, 1.0);
        float targetAspect = max(uParams.x, 0.1);
        if (curAspect < targetAspect) {
            float bar = (1.0 - (curAspect / targetAspect)) * 0.5;
            if (vUV.y < bar || vUV.y > 1.0 - bar) col = uColor;
        }
    } else if (uOp == 7) {
        float thresh = clamp(uParams.x > 0.0 ? uParams.x : 0.62, 0.05, 0.98);
        float inten  = (uParams.y > 0.0) ? uParams.y : 0.70;
        float radSc  = (uParams.z > 0.0) ? uParams.z : 1.0;
        vec2 px = radSc / uResolution;
        vec3 innerSum = vec3(0.0);
        vec3 outerSum = vec3(0.0);
        for (int k = 0; k < 12; ++k) {
            float ang = float(k) * 0.523598776;
            vec2 dir = vec2(cos(ang), sin(ang));
            vec3 s1 = texture(uTex, clamp(vUV + dir * 5.0 * px, 0.0, 1.0)).rgb;
            vec3 s2 = texture(uTex, clamp(vUV + dir * 16.0 * px, 0.0, 1.0)).rgb;
            innerSum += max(s1 - vec3(thresh), vec3(0.0)) / max(1.0 - thresh, 0.01);
            outerSum += max(s2 - vec3(thresh), vec3(0.0)) / max(1.0 - thresh, 0.01);
        }
        vec3 bSelf = max(col.rgb - vec3(thresh), vec3(0.0)) / max(1.0 - thresh, 0.01);
        vec3 bloom = (innerSum / 12.0) * 0.55 + (outerSum / 12.0) * 0.45 + bSelf * 0.12;
        col.rgb += bloom * inten;
    } else if (uOp == 8) {
        float strength = (uParams.x > 0.0) ? uParams.x : 0.55;
        float exponent = (uParams.y > 0.0) ? uParams.y : 2.2;
        vec2 q = vUV * 2.0 - 1.0;
        float rr = clamp(length(q) / 1.35, 0.0, 1.0);
        float v  = 1.0 - strength * pow(rr, exponent);
        float lum = dot(col.rgb, vec3(0.299, 0.587, 0.114));
        col.rgb *= clamp(v + 0.22 * max(lum - 0.85, 0.0), 0.0, 1.0);
    } else if (uOp == 9) {
        float amt = clamp(uParams.x, 0.0, 1.0);
        vec3 c = clamp(col.rgb, 0.0, 1.0);
        vec3 s = c * c * (3.0 - 2.0 * c);
        col.rgb = mix(c, s, amt);
    }
    oColor = col;
}
)GLSL";

const char* kTransitionFS = R"GLSL(
#version 330 core
uniform sampler2D uShotA;
uniform sampler2D uShotB;
uniform int       uType;
uniform float     uProgress;
uniform float     uAngle;
uniform float     uFeather;
uniform vec4      uColor;
in vec2 vUV;
out vec4 oColor;

void main() {
    vec2 dir = vec2(cos(uAngle), sin(uAngle));

    if (uType == 1) {
        oColor = mix(texture(uShotA, vUV), texture(uShotB, vUV), uProgress);
    } else if (uType == 2) {
        if (uProgress < 0.5) {
            float k = uProgress * 2.0;
            oColor = mix(texture(uShotA, vUV), uColor, k);
        } else {
            float k = (uProgress - 0.5) * 2.0;
            oColor = mix(uColor, texture(uShotB, vUV), k);
        }
    } else if (uType == 3) {
        float proj = dot(vUV - vec2(0.5), dir) + 0.5;
        float edge = mix(-uFeather, 1.0 + uFeather, uProgress);
        float mask = 1.0 - smoothstep(edge - uFeather, edge + uFeather, proj);
        oColor = mix(texture(uShotA, vUV), texture(uShotB, vUV), mask);
    } else if (uType == 4) {
        vec2 uvA = vUV - dir * uProgress;
        vec2 uvB = vUV + dir * (1.0 - uProgress);
        bool inB = (uvB.x >= 0.0 && uvB.x <= 1.0 && uvB.y >= 0.0 && uvB.y <= 1.0);
        oColor = inB ? texture(uShotB, uvB) : texture(uShotA, clamp(uvA, 0.0, 1.0));
    } else {
        oColor = texture(uShotA, vUV);
    }
}
)GLSL";

uint32_t compile_program(const char* vs_src, const char* fs_src) {
    auto compile = [](GLenum type, const char* src) -> uint32_t {
        uint32_t s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        return s;
    };
    uint32_t vs = compile(GL_VERTEX_SHADER, vs_src);
    uint32_t fs = compile(GL_FRAGMENT_SHADER, fs_src);
    uint32_t p  = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

void make_fbo(uint32_t w, uint32_t h, uint32_t& fbo, uint32_t& tex) {
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
}

} // namespace

OpenGLRenderer::OpenGLRenderer(uint32_t width, uint32_t height)
    : width_(width), height_(height) {
#if defined(_WIN32)
    masl_load_win32_gl();
#endif

    glGenVertexArrays(1, &empty_vao_);
    glGenBuffers(1, &cmd_tbo_buf_);
    glGenTextures(1, &cmd_tbo_tex_);
    glGenBuffers(1, &seg_tbo_buf_);
    glGenTextures(1, &seg_tbo_tex_);

    uint8_t white[4] = {255, 255, 255, 255};
    glGenTextures(1, &fallback_tex_);
    glBindTexture(GL_TEXTURE_2D, fallback_tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    sdf_prog_   = compile_program(kSdfPrimVS, kSdfPrimFS);
    blend_prog_ = compile_program(kFullScreenVS, kBlendFS);
    post_prog_  = compile_program(kFullScreenVS, kPostFS);
    trans_prog_ = compile_program(kFullScreenVS, kTransitionFS);

    create_fallback_font_atlas();
    rebuild_targets();
}

OpenGLRenderer::~OpenGLRenderer() {
    destroy_targets();
    for (uint32_t tex : asset_textures_) {
        if (tex) glDeleteTextures(1, &tex);
    }
    glDeleteProgram(sdf_prog_);
    glDeleteProgram(blend_prog_);
    glDeleteProgram(post_prog_);
    glDeleteProgram(trans_prog_);
    glDeleteTextures(1, &fallback_tex_);
    glDeleteTextures(1, &font_tex_);
    glDeleteTextures(1, &seg_tbo_tex_);
    glDeleteBuffers(1, &seg_tbo_buf_);
    glDeleteTextures(1, &cmd_tbo_tex_);
    glDeleteBuffers(1, &cmd_tbo_buf_);
    glDeleteVertexArrays(1, &empty_vao_);
}

bool OpenGLRenderer::upload_image_rgba(uint32_t asset_id, uint32_t width, uint32_t height, const uint8_t* rgba) {
    if (asset_id >= MAX_ASSETS || width == 0 || height == 0 || !rgba) return false;
    if (!asset_textures_[asset_id]) {
        glGenTextures(1, &asset_textures_[asset_id]);
    }
    glBindTexture(GL_TEXTURE_2D, asset_textures_[asset_id]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

bool OpenGLRenderer::load_image_file(uint32_t asset_id, const char* file_path) {
    if (!file_path || asset_id >= MAX_ASSETS) return false;
    int w = 0, h = 0, channels = 0;
    stbi_set_flip_vertically_on_load(0);
    uint8_t* pixels = stbi_load(file_path, &w, &h, &channels, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        std::fprintf(stderr, "[MASL GL] Failed to load image '%s': %s\n",
                     file_path, stbi_failure_reason() ? stbi_failure_reason() : "unknown error");
        return false;
    }
    bool ok = upload_image_rgba(asset_id, static_cast<uint32_t>(w), static_cast<uint32_t>(h), pixels);
    stbi_image_free(pixels);
    return ok;
}

void OpenGLRenderer::create_fallback_font_atlas() {
    constexpr uint32_t ATLAS_W = 128;
    constexpr uint32_t ATLAS_H = 48;
    uint8_t pixels[ATLAS_W * ATLAS_H] = {};

    for (uint32_t g = 0; g < 95; ++g) {
        uint32_t gx = (g % 16) * 8;
        uint32_t gy = (g / 16) * 8;
        for (uint32_t row = 0; row < 8; ++row) {
            uint8_t bits = kFallbackFont8x8[g][row];
            for (uint32_t col = 0; col < 8; ++col) {
                if (bits & (0x80u >> col)) {
                    pixels[(gy + row) * ATLAS_W + (gx + col)] = 255;
                }
            }
        }
    }

    glGenTextures(1, &font_tex_);
    glBindTexture(GL_TEXTURE_2D, font_tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_W, ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    font_is_sdf_ = false;
    uploaded_font_version_ = 0;
}

void OpenGLRenderer::sync_font_atlas_if_needed(const FramePacket& pkt) {
    if (!pkt.font_atlas_pixels || pkt.font_atlas_w == 0 || pkt.font_atlas_h == 0) {
        return;
    }
    if (pkt.font_atlas_version == uploaded_font_version_) {
        return;
    }

    glBindTexture(GL_TEXTURE_2D, font_tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8,
                 static_cast<GLsizei>(pkt.font_atlas_w),
                 static_cast<GLsizei>(pkt.font_atlas_h),
                 0, GL_RED, GL_UNSIGNED_BYTE, pkt.font_atlas_pixels);
    const GLint filt = pkt.font_atlas_is_sdf ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    font_is_sdf_ = (pkt.font_atlas_is_sdf != 0);
    uploaded_font_version_ = pkt.font_atlas_version;
}

void OpenGLRenderer::rebuild_targets() {
    destroy_targets();
    make_fbo(width_, height_, layer_fbo_,  layer_tex_);
    make_fbo(width_, height_, scene_fbo_,  scene_tex_);
    make_fbo(width_, height_, shot_b_fbo_, shot_b_tex_);
    make_fbo(width_, height_, ping_fbo_,   ping_tex_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void OpenGLRenderer::destroy_targets() {
    if (layer_fbo_)  { glDeleteFramebuffers(1, &layer_fbo_);  glDeleteTextures(1, &layer_tex_);  }
    if (scene_fbo_)  { glDeleteFramebuffers(1, &scene_fbo_);  glDeleteTextures(1, &scene_tex_);  }
    if (shot_b_fbo_) { glDeleteFramebuffers(1, &shot_b_fbo_); glDeleteTextures(1, &shot_b_tex_); }
    if (ping_fbo_)   { glDeleteFramebuffers(1, &ping_fbo_);   glDeleteTextures(1, &ping_tex_);   }
    layer_fbo_ = scene_fbo_ = shot_b_fbo_ = ping_fbo_ = 0;
}

void OpenGLRenderer::resize(uint32_t width, uint32_t height) {
    if (width == width_ && height == height_) return;
    width_ = width;
    height_ = height;
    rebuild_targets();
}

void OpenGLRenderer::draw_layer_cmds(const FramePacket& pkt,
                                     const LayerSlice& L,
                                     const float cam_xform[6]) {
    glBindFramebuffer(GL_FRAMEBUFFER, layer_fbo_);
    if (L.has_clear) {
        float r = ((L.clear_color >>  0) & 0xFF) / 255.0f;
        float g = ((L.clear_color >>  8) & 0xFF) / 255.0f;
        float b = ((L.clear_color >> 16) & 0xFF) / 255.0f;
        float a = ((L.clear_color >> 24) & 0xFF) / 255.0f;
        glClearColor(r, g, b, a);
    } else {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT);

    if (L.cmd_count == 0) return;

    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(sdf_prog_);
    glUniform1i(glGetUniformLocation(sdf_prog_, "uCommands"), 0);
    glUniform1i(glGetUniformLocation(sdf_prog_, "uFontAtlas"), 1);
    glUniform1i(glGetUniformLocation(sdf_prog_, "uFontIsSdf"), font_is_sdf_ ? 1 : 0);
    glUniform1i(glGetUniformLocation(sdf_prog_, "uPathSegs"), 2);
    glUniform1i(glGetUniformLocation(sdf_prog_, "uBlitTex"), 3);
    glUniform2f(glGetUniformLocation(sdf_prog_, "uResolution"), float(width_), float(height_));
    glUniform4f(glGetUniformLocation(sdf_prog_, "uCamRow0"),
                cam_xform[0], cam_xform[2], cam_xform[4], 0.0f);
    glUniform4f(glGetUniformLocation(sdf_prog_, "uCamRow1"),
                cam_xform[1], cam_xform[3], cam_xform[5], 0.0f);

    GLint base_loc = glGetUniformLocation(sdf_prog_, "uBaseInstance");

    uint32_t cursor = L.cmd_offset;
    uint32_t end    = L.cmd_offset + L.cmd_count;
    while (cursor < end) {
        const DrawCmd& first = pkt.commands[cursor];
        bool is_blit = (first.type == static_cast<uint32_t>(PrimType::Blit));
        uint32_t run = 1;

        if (is_blit) {
            while (cursor + run < end &&
                   pkt.commands[cursor + run].type == static_cast<uint32_t>(PrimType::Blit) &&
                   pkt.commands[cursor + run].asset_id == first.asset_id) {
                ++run;
            }
            uint32_t aid = first.asset_id;
            uint32_t tex = (aid < MAX_ASSETS && asset_textures_[aid]) ? asset_textures_[aid] : fallback_tex_;
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, tex);
        } else {
            while (cursor + run < end &&
                   pkt.commands[cursor + run].type != static_cast<uint32_t>(PrimType::Blit)) {
                ++run;
            }
        }

        glUniform1i(base_loc, static_cast<int>(cursor));
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, run);
        cursor += run;
    }

    glDisable(GL_BLEND);
}

void OpenGLRenderer::render_shot_to_target(const FramePacket& pkt,
                                           const ShotSlice& shot,
                                           uint32_t& dst_fbo,
                                           uint32_t& dst_tex) {
    glBindFramebuffer(GL_FRAMEBUFFER, dst_fbo);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    for (uint32_t i = 0; i < shot.layer_count; ++i) {
        const LayerSlice& L = pkt.layers[shot.layer_offset + i];
        draw_layer_cmds(pkt, L, shot.camera.xform);

        glBindFramebuffer(GL_FRAMEBUFFER, ping_fbo_);
        glUseProgram(blend_prog_);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dst_tex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, layer_tex_);
        glUniform1i(glGetUniformLocation(blend_prog_, "uDst"), 0);
        glUniform1i(glGetUniformLocation(blend_prog_, "uSrc"), 1);
        glUniform1i(glGetUniformLocation(blend_prog_, "uBlendMode"), static_cast<int>(L.blend));
        glUniform1f(glGetUniformLocation(blend_prog_, "uOpacity"), L.opacity);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        std::swap(dst_fbo, ping_fbo_);
        std::swap(dst_tex, ping_tex_);
    }

    for (uint32_t i = 0; i < shot.post_count; ++i) {
        const PostPass& P = pkt.post_passes[shot.post_offset + i];
        glBindFramebuffer(GL_FRAMEBUFFER, ping_fbo_);
        glUseProgram(post_prog_);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dst_tex);
        glUniform1i(glGetUniformLocation(post_prog_, "uTex"), 0);
        glUniform2f(glGetUniformLocation(post_prog_, "uResolution"), float(width_), float(height_));
        glUniform1i(glGetUniformLocation(post_prog_, "uOp"), static_cast<int>(P.op));
        glUniform4f(glGetUniformLocation(post_prog_, "uColor"),
                    ((P.color >>  0) & 0xFF) / 255.0f,
                    ((P.color >>  8) & 0xFF) / 255.0f,
                    ((P.color >> 16) & 0xFF) / 255.0f,
                    ((P.color >> 24) & 0xFF) / 255.0f);
        glUniform4fv(glGetUniformLocation(post_prog_, "uParams"), 1, P.params);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        std::swap(dst_fbo, ping_fbo_);
        std::swap(dst_tex, ping_tex_);
    }
}

void OpenGLRenderer::render(const FramePacket& pkt) {
    glViewport(0, 0, width_, height_);
    glBindVertexArray(empty_vao_);

    sync_font_atlas_if_needed(pkt);

    if (pkt.command_count > 0) {
        glBindBuffer(GL_TEXTURE_BUFFER, cmd_tbo_buf_);
        glBufferData(GL_TEXTURE_BUFFER,
                     pkt.command_count * sizeof(DrawCmd),
                     pkt.commands,
                     GL_STREAM_DRAW);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_BUFFER, cmd_tbo_tex_);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, cmd_tbo_buf_);
    }

    if (pkt.path_seg_count > 0) {
        glBindBuffer(GL_TEXTURE_BUFFER, seg_tbo_buf_);
        glBufferData(GL_TEXTURE_BUFFER,
                     pkt.path_seg_count * sizeof(PathSeg),
                     pkt.path_segments,
                     GL_STREAM_DRAW);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_BUFFER, seg_tbo_tex_);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, seg_tbo_buf_);
    }

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, font_tex_);

    if (pkt.shot_count == 0) {
        glBindFramebuffer(GL_FRAMEBUFFER, scene_fbo_);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        render_shot_to_target(pkt, pkt.shots[0], scene_fbo_, scene_tex_);

        if (pkt.shot_count == 2 && pkt.transition.type != TransitionType::None) {
            render_shot_to_target(pkt, pkt.shots[1], shot_b_fbo_, shot_b_tex_);

            glBindFramebuffer(GL_FRAMEBUFFER, ping_fbo_);
            glUseProgram(trans_prog_);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene_tex_);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, shot_b_tex_);
            glUniform1i(glGetUniformLocation(trans_prog_, "uShotA"), 0);
            glUniform1i(glGetUniformLocation(trans_prog_, "uShotB"), 1);
            glUniform1i(glGetUniformLocation(trans_prog_, "uType"), static_cast<int>(pkt.transition.type));
            glUniform1f(glGetUniformLocation(trans_prog_, "uProgress"), pkt.transition.progress);
            glUniform1f(glGetUniformLocation(trans_prog_, "uAngle"), pkt.transition.angle_rad);
            glUniform1f(glGetUniformLocation(trans_prog_, "uFeather"), pkt.transition.feather);
            glUniform4f(glGetUniformLocation(trans_prog_, "uColor"),
                        ((pkt.transition.color >>  0) & 0xFF) / 255.0f,
                        ((pkt.transition.color >>  8) & 0xFF) / 255.0f,
                        ((pkt.transition.color >> 16) & 0xFF) / 255.0f,
                        ((pkt.transition.color >> 24) & 0xFF) / 255.0f);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

            std::swap(scene_fbo_, ping_fbo_);
            std::swap(scene_tex_, ping_tex_);
        }

        if (pkt.has_caption_layer) {
            draw_layer_cmds(pkt, pkt.caption_layer, pkt.camera.xform);

            glBindFramebuffer(GL_FRAMEBUFFER, ping_fbo_);
            glUseProgram(blend_prog_);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene_tex_);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, layer_tex_);
            glUniform1i(glGetUniformLocation(blend_prog_, "uDst"), 0);
            glUniform1i(glGetUniformLocation(blend_prog_, "uSrc"), 1);
            glUniform1i(glGetUniformLocation(blend_prog_, "uBlendMode"), static_cast<int>(pkt.caption_layer.blend));
            glUniform1f(glGetUniformLocation(blend_prog_, "uOpacity"), pkt.caption_layer.opacity);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

            std::swap(scene_fbo_, ping_fbo_);
            std::swap(scene_tex_, ping_tex_);
        }
    }

    if (pkt.has_hud_layer && pkt.hud_layer.cmd_count > 0) {
        draw_layer_cmds(pkt, pkt.hud_layer, pkt.camera.xform);

        glBindFramebuffer(GL_FRAMEBUFFER, ping_fbo_);
        glUseProgram(blend_prog_);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene_tex_);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, layer_tex_);
        glUniform1i(glGetUniformLocation(blend_prog_, "uDst"), 0);
        glUniform1i(glGetUniformLocation(blend_prog_, "uSrc"), 1);
        glUniform1i(glGetUniformLocation(blend_prog_, "uBlendMode"), static_cast<int>(pkt.hud_layer.blend));
        glUniform1f(glGetUniformLocation(blend_prog_, "uOpacity"), pkt.hud_layer.opacity);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        std::swap(scene_fbo_, ping_fbo_);
        std::swap(scene_tex_, ping_tex_);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void OpenGLRenderer::blit_to_screen(uint32_t window_w, uint32_t window_h) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, window_w, window_h);
    glClearColor(0.06f, 0.06f, 0.07f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    float src_aspect = float(width_) / std::max(float(height_), 1.0f);
    float dst_aspect = float(window_w) / std::max(float(window_h), 1.0f);
    int vx = 0, vy = 0, vw = int(window_w), vh = int(window_h);
    if (dst_aspect > src_aspect) {
        vw = int(float(window_h) * src_aspect);
        vx = (int(window_w) - vw) / 2;
    } else {
        vh = int(float(window_w) / src_aspect);
        vy = (int(window_h) - vh) / 2;
    }
    glViewport(vx, vy, vw, vh);

    glBindVertexArray(empty_vao_);
    glUseProgram(post_prog_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene_tex_);
    glUniform1i(glGetUniformLocation(post_prog_, "uTex"), 0);
    glUniform2f(glGetUniformLocation(post_prog_, "uResolution"), float(width_), float(height_));
    glUniform1i(glGetUniformLocation(post_prog_, "uOp"), 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

} // namespace masl
