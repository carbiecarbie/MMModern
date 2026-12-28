#include "platform/sdl/SdlCrtFilter.h"
#include <SDL.h>
#include <SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace mmodern {
namespace {

template<class T> T entry(const char *name) {
    auto proc = reinterpret_cast<T>(SDL_GL_GetProcAddress(name));
    if (!proc) throw std::runtime_error(std::string("OpenGL is missing ") + name);
    return proc;
}

// Both looks start from the CRT effect of PSModern (GPL-3.0-or-later),
// recalibrated from a television to a PC monitor (milestone 126). Light is added
// linearly: the frame's glow is blurred at the game's resolution, then one pass at
// output size draws the lines, adds the glow and lays the phosphor texture over it.
constexpr char vertex[] = R"(#version 120
varying vec2 uv;
void main() {
    gl_Position = gl_Vertex;
    uv = gl_Vertex.xy * 0.5 + 0.5;
})";
constexpr char blurFragment[] = R"(#version 120
uniform sampler2D source;
uniform vec2 direction;
uniform float sigma;
uniform float decode;
varying vec2 uv;
void main() {
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -12; i <= 12; ++i) {
        float d = float(i), weight = exp(-0.5 * d*d / (sigma*sigma));
        vec3 colour = texture2D(source, clamp(uv + direction * d, vec2(0.002), vec2(0.998))).rgb;
        sum += weight * (decode > 0.5 ? pow(colour, vec3(2.2)) : colour);
        total += weight;
    }
    gl_FragColor = vec4(sum / total, 1.0);
})";
constexpr char tubeFragment[] = R"(#version 120
uniform sampler2D source, nearGlow, wideGlow;
uniform vec2 sourceSize, outputSize, origin;
uniform float lines, softness, beamDark, beamBright, mask, slot, period;
uniform float nearAmount, wideAmount, corners, black, gain;
varying vec2 uv;
vec3 pixel(float x, float row) {
    vec2 at = vec2(clamp(x, 0.0, sourceSize.x - 1.0), clamp(row, 0.0, sourceSize.y - 1.0));
    return pow(texture2D(source, (at + 0.5) / sourceSize).rgb, vec3(2.2));
}
// A soft beam across the game's pixels of one row.
vec3 beamAt(float x, float row) {
    float first = floor(x), total = 0.0;
    vec3 sum = vec3(0.0);
    for (int i = -2; i <= 2; ++i) {
        float p = first + float(i), d = p + 0.5 - x, weight = exp(-0.5 * d*d / (softness*softness));
        sum += weight * pixel(p, row);
        total += weight;
    }
    return sum / total;
}
void main() {
    vec2 p = vec2(uv.x, 1.0 - uv.y), q = p * 2.0 - 1.0;
    // Bright lines are wider than dark ones. A line never gets narrower than
    // the output can draw, so small windows lose the lines and not the light.
    float y = p.y * lines, first = floor(y - 0.5), row = lines / outputSize.y;
    vec3 light = vec3(0.0);
    for (int i = -1; i <= 2; ++i) {
        float line = first + float(i), d = line + 0.5 - y;
        vec3 colour = beamAt(p.x * sourceSize.x, floor((line + 0.5) * sourceSize.y / lines));
        vec3 width = mix(vec3(beamDark), vec3(beamBright), sqrt(clamp(colour, 0.0, 1.0)));
        width = max(sqrt(width*width + row*row / 12.0), vec3(0.55 * row));
        light += colour * exp(-0.5 * d*d / (width*width)) / (2.5066 * width);
    }
    light = light * (1.0 - nearAmount) + texture2D(nearGlow, p).rgb * nearAmount
          + texture2D(wideGlow, p).rgb * wideAmount;
    // The texture keeps the average light, so it fades where a colour has no
    // room left to get brighter.
    vec2 at = gl_FragCoord.xy - origin;
    vec3 stripe = cos(6.2831853 * (at.x / period - vec3(1.0, 3.0, 5.0) / 6.0));
    float gap = cos(6.2831853 * (at.y / (period * 3.0) + 0.5 * mod(floor(at.x / period), 2.0)));
    vec3 room = clamp((1.0 / max(light, vec3(0.001)) - 1.0) / (mask + slot + 0.0001), 0.35, 1.0);
    light *= 1.0 + (mask * stripe + slot * gap) * room;
    light = light * gain * (1.0 - corners * dot(q*q, q*q) * 0.5) + black;
    light = mix(light, vec3(0.82) + 0.18 * (1.0 - exp(-(light - 0.82) / 0.18)), step(0.82, light));
    gl_FragColor = vec4(pow(clamp(light, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
})";

// The two looks the maintainer chose from pictures of the game.
struct Look {
    float lines, softness, beamDark, beamBright;
    float mask, slot, pitch; // pitch: phosphor groups across the picture
    float nearAmount, wideAmount, corners, black, gain;
};
constexpr Look vgaMonitor{400, 0.40f, 0.27f, 0.40f, 0.22f, 0.04f, 900, 0.12f, 0.020f, 0, 0, 1.05f};
constexpr Look stylizedCrt{200, 0.48f, 0.22f, 0.38f, 0.36f, 0.12f, 560, 0.20f, 0.07f, 0.10f, 0.0008f, 1.16f};

} // namespace

struct SdlCrtFilter::Program {
    PFNGLCREATESHADERPROC createShader = entry<PFNGLCREATESHADERPROC>("glCreateShader");
    PFNGLSHADERSOURCEPROC shaderSource = entry<PFNGLSHADERSOURCEPROC>("glShaderSource");
    PFNGLCOMPILESHADERPROC compileShader = entry<PFNGLCOMPILESHADERPROC>("glCompileShader");
    PFNGLGETSHADERIVPROC getShader = entry<PFNGLGETSHADERIVPROC>("glGetShaderiv");
    PFNGLGETSHADERINFOLOGPROC shaderLog = entry<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog");
    PFNGLDELETESHADERPROC deleteShader = entry<PFNGLDELETESHADERPROC>("glDeleteShader");
    PFNGLCREATEPROGRAMPROC createProgram = entry<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
    PFNGLATTACHSHADERPROC attach = entry<PFNGLATTACHSHADERPROC>("glAttachShader");
    PFNGLLINKPROGRAMPROC link = entry<PFNGLLINKPROGRAMPROC>("glLinkProgram");
    PFNGLGETPROGRAMIVPROC getProgram = entry<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
    PFNGLGETPROGRAMINFOLOGPROC programLog = entry<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog");
    PFNGLDELETEPROGRAMPROC deleteProgram = entry<PFNGLDELETEPROGRAMPROC>("glDeleteProgram");
    PFNGLUSEPROGRAMPROC use = entry<PFNGLUSEPROGRAMPROC>("glUseProgram");
    PFNGLGETUNIFORMLOCATIONPROC location = entry<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
    PFNGLUNIFORM1FPROC set1 = entry<PFNGLUNIFORM1FPROC>("glUniform1f");
    PFNGLUNIFORM2FPROC set2 = entry<PFNGLUNIFORM2FPROC>("glUniform2f");
    PFNGLUNIFORM1IPROC setInt = entry<PFNGLUNIFORM1IPROC>("glUniform1i");
    PFNGLACTIVETEXTUREPROC activeTexture = entry<PFNGLACTIVETEXTUREPROC>("glActiveTexture");
    PFNGLGENFRAMEBUFFERSPROC genFramebuffers = entry<PFNGLGENFRAMEBUFFERSPROC>("glGenFramebuffers");
    PFNGLDELETEFRAMEBUFFERSPROC deleteFramebuffers = entry<PFNGLDELETEFRAMEBUFFERSPROC>("glDeleteFramebuffers");
    PFNGLBINDFRAMEBUFFERPROC bindFramebuffer = entry<PFNGLBINDFRAMEBUFFERPROC>("glBindFramebuffer");
    PFNGLFRAMEBUFFERTEXTURE2DPROC framebufferTexture = entry<PFNGLFRAMEBUFFERTEXTURE2DPROC>("glFramebufferTexture2D");
    PFNGLCHECKFRAMEBUFFERSTATUSPROC framebufferStatus = entry<PFNGLCHECKFRAMEBUFFERSTATUSPROC>("glCheckFramebufferStatus");
    decltype(&glGetIntegerv) getInt = entry<decltype(getInt)>("glGetIntegerv");
    decltype(&glPushAttrib) push = entry<decltype(push)>("glPushAttrib");
    decltype(&glPopAttrib) pop = entry<decltype(pop)>("glPopAttrib");
    decltype(&glViewport) viewport = entry<decltype(viewport)>("glViewport");
    decltype(&glDisable) disable = entry<decltype(disable)>("glDisable");
    decltype(&glRectf) rectangle = entry<decltype(rectangle)>("glRectf");
    decltype(&glGenTextures) genTextures = entry<decltype(genTextures)>("glGenTextures");
    decltype(&glDeleteTextures) deleteTextures = entry<decltype(deleteTextures)>("glDeleteTextures");
    decltype(&glBindTexture) bindTexture = entry<decltype(bindTexture)>("glBindTexture");
    decltype(&glTexImage2D) texImage = entry<decltype(texImage)>("glTexImage2D");
    decltype(&glTexParameteri) texParameter = entry<decltype(texParameter)>("glTexParameteri");

    // Glow textures at the game's resolution: the near and wide results, and a
    // working one between two passes.
    enum { Near, Wide, Work, GlowCount };
    GLuint blur = 0, tube = 0, textures[GlowCount]{}, framebuffers[GlowCount]{};
    int glowWidth = 0, glowHeight = 0;
    SDL_GLContext context = SDL_GL_GetCurrentContext();
    ~Program() {
        if (context != SDL_GL_GetCurrentContext()) return;
        deleteFramebuffers(GlowCount, framebuffers);
        deleteTextures(GlowCount, textures);
        if (blur) deleteProgram(blur);
        if (tube) deleteProgram(tube);
    }

    void addShader(GLuint program, GLenum type, const char *source) {
        GLuint shader = createShader(type);
        shaderSource(shader, 1, &source, nullptr);
        compileShader(shader);
        GLint compiled = 0;
        getShader(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char message[512]{};
            shaderLog(shader, sizeof(message), nullptr, message);
            deleteShader(shader);
            throw std::runtime_error(std::string("CRT shader compilation failed: ") + message);
        }
        attach(program, shader);
        deleteShader(shader);
    }
    void build(GLuint &program, const char *fragment) {
        program = createProgram();
        addShader(program, GL_VERTEX_SHADER, vertex);
        addShader(program, GL_FRAGMENT_SHADER, fragment);
        link(program);
        GLint linked = 0;
        getProgram(program, GL_LINK_STATUS, &linked);
        if (!linked) {
            char message[512]{};
            programLog(program, sizeof(message), nullptr, message);
            throw std::runtime_error(std::string("CRT shader link failed: ") + message);
        }
    }
    void initialize() {
        build(blur, blurFragment);
        build(tube, tubeFragment);
        genTextures(GlowCount, textures);
        genFramebuffers(GlowCount, framebuffers);
    }
    // Leaves texture and framebuffer bindings changed; draw() restores them.
    void sizeGlow(int width, int height) {
        if (width == glowWidth && height == glowHeight) return;
        // Dark glow needs more than 8 bits. Drivers without float targets get
        // 8-bit ones, where faint glow only loses a few steps.
        for (GLint format : {GLint(GL_RGBA16F), GLint(GL_RGBA8)}) {
            bool complete = true;
            for (int i = 0; i < GlowCount; ++i) {
                bindTexture(GL_TEXTURE_2D, textures[i]);
                for (GLenum name : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER})
                    texParameter(GL_TEXTURE_2D, name, GL_LINEAR);
                for (GLenum name : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T})
                    texParameter(GL_TEXTURE_2D, name, GL_CLAMP_TO_EDGE);
                texImage(GL_TEXTURE_2D, 0, format, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                bindFramebuffer(GL_FRAMEBUFFER, framebuffers[i]);
                framebufferTexture(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textures[i], 0);
                complete = complete && framebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            }
            if (complete) {
                glowWidth = width;
                glowHeight = height;
                return;
            }
        }
        throw std::runtime_error("The OpenGL driver cannot draw to a texture");
    }
    void set(GLuint program, const char *name, float value) { set1(location(program, name), value); }
    void set(GLuint program, const char *name, float x, float y) { set2(location(program, name), x, y); }
    // One horizontal and one vertical pass from a texture to a glow texture.
    void glow(GLuint from, int to, float sigmaX, float sigmaY, bool decode) {
        for (bool vertical : {false, true}) {
            bindFramebuffer(GL_FRAMEBUFFER, framebuffers[vertical ? to : Work]);
            bindTexture(GL_TEXTURE_2D, vertical ? textures[Work] : from);
            set(blur, "direction", vertical ? 0.0f : 1.0f / glowWidth, vertical ? 1.0f / glowHeight : 0.0f);
            set(blur, "sigma", vertical ? sigmaY : sigmaX);
            set(blur, "decode", decode && !vertical ? 1.0f : 0.0f);
            rectangle(-1, -1, 1, 1);
        }
    }
};

SdlCrtFilter::SdlCrtFilter() = default;
SdlCrtFilter::~SdlCrtFilter() = default;

void SdlCrtFilter::reset() {
    _program.reset();
    _error.clear();
}

bool SdlCrtFilter::draw(SDL_Renderer *renderer, SDL_Texture *frame, int width, int height,
        PictureRect picture, int outputHeight, PictureFilter filter) {
    if (!_error.empty()) return false;
    if (!_program) {
        SDL_RendererInfo info{};
        if (SDL_GetRendererInfo(renderer, &info) || std::string_view(info.name) != "opengl") {
            _error = "Desktop OpenGL is unavailable";
            return false;
        }
    }

    float tw = 0, th = 0;
    if (SDL_RenderFlush(renderer) || SDL_GL_BindTexture(frame, &tw, &th)) {
        _error = SDL_GetError();
        return false;
    }
    // Binding activates this renderer's context, including on return from
    // a nested game window. Create and delete programs only in their owner.
    struct Unbind {
        SDL_Texture *texture;
        ~Unbind() { SDL_GL_UnbindTexture(texture); }
    } unbind{frame};
    // Rectangle textures and textures padded to a power of two.
    if (tw != 1 || th != 1) {
        _error = "The OpenGL driver cannot use the frame's texture size";
        return false;
    }
    if (!_program || _program->context != SDL_GL_GetCurrentContext()) {
        try {
            _program = std::make_unique<Program>();
            _program->initialize();
        } catch (const std::exception &error) {
            _error = error.what();
            _program.reset();
            return false;
        }
    }
    auto &gl = *_program;
    GLint previousProgram = 0, previousFramebuffer = 0, frameTexture = 0;
    gl.getInt(GL_CURRENT_PROGRAM, &previousProgram);
    gl.getInt(GL_FRAMEBUFFER_BINDING, &previousFramebuffer);
    gl.getInt(GL_TEXTURE_BINDING_2D, &frameTexture);
    gl.push(GL_VIEWPORT_BIT | GL_ENABLE_BIT | GL_TEXTURE_BIT);
    struct Restore {
        Program &gl;
        GLuint program, framebuffer;
        ~Restore() {
            gl.bindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            gl.use(program);
            gl.pop();
        }
    };
    try {
        const Restore restore{gl, GLuint(previousProgram), GLuint(previousFramebuffer)};
        gl.activeTexture(GL_TEXTURE0);
        gl.sizeGlow(width, height);
        gl.disable(GL_SCISSOR_TEST);
        gl.disable(GL_BLEND);

        gl.viewport(0, 0, width, height);
        gl.use(gl.blur);
        gl.setInt(gl.location(gl.blur, "source"), 0);
        gl.glow(GLuint(frameTexture), Program::Near, 1.1f, 1.0f, true);
        // Two passes in a row spread about as one with sigma 11 by 10.
        gl.glow(gl.textures[Program::Near], Program::Wide, 7, 6, false);
        gl.glow(gl.textures[Program::Wide], Program::Wide, 9, 8, false);

        const Look &look = filter == PictureFilter::CrtPhosphor ? stylizedCrt : vgaMonitor;
        const int bottom = outputHeight - picture.y - picture.height;
        gl.bindFramebuffer(GL_FRAMEBUFFER, GLuint(previousFramebuffer));
        gl.viewport(picture.x, bottom, picture.width, picture.height);
        gl.use(gl.tube);
        const std::pair<const char *, GLuint> inputs[]{{"source", GLuint(frameTexture)},
            {"nearGlow", gl.textures[Program::Near]}, {"wideGlow", gl.textures[Program::Wide]}};
        for (int unit = 2; unit >= 0; --unit) {
            gl.activeTexture(GL_TEXTURE0 + unit);
            gl.bindTexture(GL_TEXTURE_2D, inputs[unit].second);
            gl.setInt(gl.location(gl.tube, inputs[unit].first), unit);
        }
        gl.set(gl.tube, "sourceSize", float(width), float(height));
        gl.set(gl.tube, "outputSize", float(picture.width), float(picture.height));
        gl.set(gl.tube, "origin", float(picture.x), float(bottom));
        // A phosphor group needs three output pixels. Below that the texture
        // stays three wide and fades instead of turning into a coarse grid.
        const float group = picture.width / look.pitch;
        const float strength = std::clamp(group / 3, 0.3f, 1.0f);
        const std::pair<const char *, float> values[]{
            {"lines", look.lines}, {"softness", look.softness}, {"beamDark", look.beamDark},
            {"beamBright", look.beamBright}, {"mask", look.mask * strength}, {"slot", look.slot * strength},
            {"period", std::max(3.0f, std::round(group))}, {"nearAmount", look.nearAmount},
            {"wideAmount", look.wideAmount}, {"corners", look.corners}, {"black", look.black}, {"gain", look.gain}};
        for (const auto &[name, value] : values) gl.set(gl.tube, name, value);
        gl.rectangle(-1, -1, 1, 1);
    } catch (const std::exception &error) {
        _error = error.what();
        _program.reset();
        return false;
    }
    return true;
}

} // namespace mmodern
