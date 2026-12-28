#include "plib/gnw/hd.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>

#include "plib/gnw/debug.h"
#include "plib/gnw/hd_weights.h"

namespace fallout {

// The network has `HD_LAYERS` convolutions 3x3. Every one of them needs one more
// row of pixels on every side, so the first results are larger than the picture.
#define HD_GROWTH (HD_LAYERS - 1)
#define HD_TEXTURES (HD_CHANNELS / 4)
#define HD_LAST_TEXTURES ((HD_LAST_CHANNELS + 3) / 4)
#define HD_MAX_TEXTURES 8

#define HD_UNAVAILABLE 1e9

// OpenGL is not linked, functions are taken from the library loaded by SDL.
#define HD_OLD_FUNCTIONS(F) \
    F(Begin)                \
    F(BindTexture)          \
    F(DeleteTextures)       \
    F(Disable)              \
    F(Enable)               \
    F(End)                  \
    F(Finish)               \
    F(GenTextures)          \
    F(GetError)             \
    F(GetIntegerv)          \
    F(GetString)            \
    F(PixelStorei)          \
    F(PopAttrib)            \
    F(PopClientAttrib)      \
    F(PushAttrib)           \
    F(PushClientAttrib)     \
    F(ReadPixels)           \
    F(Scissor)              \
    F(TexImage2D)           \
    F(TexParameteri)        \
    F(TexSubImage2D)        \
    F(Vertex2f)             \
    F(Viewport)

#define HD_NEW_FUNCTIONS(F)                                      \
    F(ActiveTexture, PFNGLACTIVETEXTUREPROC)                     \
    F(AttachShader, PFNGLATTACHSHADERPROC)                       \
    F(BindFramebuffer, PFNGLBINDFRAMEBUFFERPROC)                 \
    F(CheckFramebufferStatus, PFNGLCHECKFRAMEBUFFERSTATUSPROC)   \
    F(CompileShader, PFNGLCOMPILESHADERPROC)                     \
    F(CreateProgram, PFNGLCREATEPROGRAMPROC)                     \
    F(CreateShader, PFNGLCREATESHADERPROC)                       \
    F(DeleteFramebuffers, PFNGLDELETEFRAMEBUFFERSPROC)           \
    F(DeleteProgram, PFNGLDELETEPROGRAMPROC)                     \
    F(DeleteShader, PFNGLDELETESHADERPROC)                       \
    F(DrawBuffers, PFNGLDRAWBUFFERSPROC)                         \
    F(FramebufferTexture2D, PFNGLFRAMEBUFFERTEXTURE2DPROC)       \
    F(GenFramebuffers, PFNGLGENFRAMEBUFFERSPROC)                 \
    F(GetProgramiv, PFNGLGETPROGRAMIVPROC)                       \
    F(GetShaderInfoLog, PFNGLGETSHADERINFOLOGPROC)               \
    F(GetShaderiv, PFNGLGETSHADERIVPROC)                         \
    F(GetUniformLocation, PFNGLGETUNIFORMLOCATIONPROC)           \
    F(LinkProgram, PFNGLLINKPROGRAMPROC)                         \
    F(ShaderSource, PFNGLSHADERSOURCEPROC)                       \
    F(Uniform1i, PFNGLUNIFORM1IPROC)                             \
    F(Uniform2i, PFNGLUNIFORM2IPROC)                             \
    F(UseProgram, PFNGLUSEPROGRAMPROC)

typedef struct GlFunctions {
#define HD_DECLARE_OLD(name) decltype(&::gl##name) name;
#define HD_DECLARE_NEW(name, type) type name;
    HD_OLD_FUNCTIONS(HD_DECLARE_OLD)
    HD_NEW_FUNCTIONS(HD_DECLARE_NEW)
} GlFunctions;

typedef struct HdLayer {
    int inputs;
    int outputs;
    const float* weights; // [output][input][y][x]
    const float* biases;
    const float* slopes; // `NULL` in the last layer
} HdLayer;

typedef struct HdPass {
    GLuint program;
    GLint sizeLocation;
    GLuint framebuffer;
    GLuint textures[HD_MAX_TEXTURES];
    int texturesLength;
} HdPass;

static GlFunctions gl;
static SDL_Renderer* gHdRenderer = NULL;
static std::vector<float> gHdWeights;
static HdLayer gHdLayers[HD_LAYERS];
static HdPass gHdPasses[HD_LAYERS];
static GLuint gHdLastProgram = 0;
static GLint gHdLastMaskLocation = -1;
static GLuint gHdLastFramebuffer = 0;
static GLuint gHdPictureTexture = 0;
static int gHdAllocatedWidth = 0;
static int gHdAllocatedHeight = 0;

static SDL_Texture* gHdResult = NULL;
static int gHdWidth = 0;
static int gHdHeight = 0;
static bool gHdMask = false;
static std::vector<Uint32> gHdPicture;

static double gHdCostPerPixel = HD_UNAVAILABLE;

static float decodeHalf(unsigned short value)
{
    int exponent = (value >> 10) & 0x1F;
    int fraction = value & 0x3FF;
    float result = exponent == 0 ? ldexpf((float)fraction, -24) : ldexpf((float)(fraction + 1024), exponent - 25);
    return (value & 0x8000) != 0 ? -result : result;
}

static void loadWeights()
{
    int length = sizeof(kHdWeights) / sizeof(kHdWeights[0]);
    gHdWeights.resize(length);
    for (int index = 0; index < length; index++) {
        gHdWeights[index] = decodeHalf(kHdWeights[index]);
    }

    const float* pointer = gHdWeights.data();
    for (int index = 0; index < HD_LAYERS; index++) {
        HdLayer* layer = &(gHdLayers[index]);
        layer->inputs = index == 0 ? 3 : HD_CHANNELS;
        layer->outputs = index == HD_LAYERS - 1 ? HD_LAST_CHANNELS : HD_CHANNELS;
        layer->weights = pointer;
        pointer += layer->outputs * layer->inputs * 9;
        layer->biases = pointer;
        pointer += layer->outputs;
        layer->slopes = NULL;
        if (index != HD_LAYERS - 1) {
            layer->slopes = pointer;
            pointer += layer->outputs;
        }
    }
}

static void appendVector(std::string& text, const float values[4])
{
    char buffer[96];
    snprintf(buffer, sizeof(buffer), "%.6f,%.6f,%.6f,%.6f", values[0], values[1], values[2], values[3]);
    text += buffer;
}

// One convolution. Writes 4 channels to every texture.
static std::string layerSource(const HdLayer* layer, bool isFirst)
{
    int inputTextures = (layer->inputs + 3) / 4;
    int outputTextures = (layer->outputs + 3) / 4;
    char buffer[128];

    std::string text = "#version 130\n";
    for (int index = 0; index < inputTextures; index++) {
        snprintf(buffer, sizeof(buffer), "uniform sampler2D t%d;\n", index);
        text += buffer;
    }
    text += "uniform ivec2 size;\nvoid main(){\nivec2 p=ivec2(gl_FragCoord.xy);\nvec4 a;\n";

    for (int output = 0; output < outputTextures; output++) {
        float values[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        for (int row = 0; row < 4 && output * 4 + row < layer->outputs; row++) {
            values[row] = layer->biases[output * 4 + row];
        }
        snprintf(buffer, sizeof(buffer), "vec4 o%d=vec4(", output);
        text += buffer;
        appendVector(text, values);
        text += ");\n";
    }

    for (int input = 0; input < inputTextures; input++) {
        for (int position = 0; position < 9; position++) {
            int x = position % 3 - 1;
            int y = position / 3 - 1;
            if (isFirst) {
                snprintf(buffer, sizeof(buffer), "a=texelFetch(t%d,clamp(p+ivec2(%d,%d),ivec2(0),size-1),0);\n", input, x - HD_GROWTH, y - HD_GROWTH);
            } else {
                snprintf(buffer, sizeof(buffer), "a=texelFetch(t%d,p+ivec2(%d,%d),0);\n", input, x, y);
            }
            text += buffer;

            for (int output = 0; output < outputTextures; output++) {
                snprintf(buffer, sizeof(buffer), "o%d+=mat4(", output);
                text += buffer;
                for (int column = 0; column < 4; column++) {
                    float values[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                    int inputIndex = input * 4 + column;
                    for (int row = 0; row < 4; row++) {
                        int outputIndex = output * 4 + row;
                        if (inputIndex < layer->inputs && outputIndex < layer->outputs) {
                            values[row] = layer->weights[(outputIndex * layer->inputs + inputIndex) * 9 + position];
                        }
                    }
                    if (column != 0) {
                        text += ",";
                    }
                    appendVector(text, values);
                }
                text += ")*a;\n";
            }
        }
    }

    for (int output = 0; output < outputTextures; output++) {
        if (layer->slopes != NULL) {
            snprintf(buffer, sizeof(buffer), "gl_FragData[%d]=max(o%d,0.0)+min(o%d,0.0)*vec4(", output, output, output);
            text += buffer;
            appendVector(text, layer->slopes + output * 4);
            text += ");\n";
        } else {
            snprintf(buffer, sizeof(buffer), "gl_FragData[%d]=o%d;\n", output, output);
            text += buffer;
        }
    }
    text += "}\n";
    return text;
}

// Puts 9 pixels of the result in their places and adds the original color.
static std::string lastSource()
{
    char buffer[160];
    std::string text = "#version 130\nuniform sampler2D picture;\nuniform ivec2 size;\nuniform int mask;\n";
    for (int index = 0; index < HD_LAST_TEXTURES; index++) {
        snprintf(buffer, sizeof(buffer), "uniform sampler2D t%d;\n", index);
        text += buffer;
    }
    snprintf(buffer, sizeof(buffer), "void main(){\nivec2 o=ivec2(gl_FragCoord.xy);\nivec2 p=o/3;\nint i=(o.y-p.y*3)*3+o.x-p.x*3;\nfloat v[%d];\nvec4 a;\n", HD_LAST_TEXTURES * 4);
    text += buffer;
    for (int index = 0; index < HD_LAST_TEXTURES; index++) {
        snprintf(buffer, sizeof(buffer), "a=texelFetch(t%d,p+ivec2(%d),0);v[%d]=a.x;v[%d]=a.y;v[%d]=a.z;v[%d]=a.w;\n", index, HD_GROWTH, index * 4, index * 4 + 1, index * 4 + 2, index * 4 + 3);
        text += buffer;
    }
    text += "vec3 c=texelFetch(picture,p,0).rgb+vec3(v[i],v[9+i],v[18+i]);\n"
            "float alpha=1.0;\n"
            "if(mask!=0){\n"
            "alpha=0.0;\n"
            "vec2 f=(vec2(o)+0.5)/3.0;\n"
            "for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){\n"
            "ivec2 q=clamp(p+ivec2(x,y),ivec2(0),size-1);\n"
            "if(texelFetch(picture,q,0).a>0.5){\n"
            "vec2 d=max(abs(f-vec2(q)-0.5)-0.5,0.0);\n"
            "alpha=max(alpha,clamp(1.8-length(d),0.0,1.0));\n"
            "}}}\n"
            "gl_FragColor=vec4(clamp(c,0.0,1.0),alpha);\n}\n";
    return text;
}

static GLuint buildProgram(const std::string& fragmentSource)
{
    const char* sources[2] = { "#version 130\nvoid main(){gl_Position=gl_Vertex;}\n", fragmentSource.c_str() };
    GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };

    GLuint program = gl.CreateProgram();
    bool ok = program != 0;
    for (int index = 0; index < 2 && ok; index++) {
        GLuint shader = gl.CreateShader(types[index]);
        gl.ShaderSource(shader, 1, &(sources[index]), NULL);
        gl.CompileShader(shader);

        GLint status = 0;
        gl.GetShaderiv(shader, GL_COMPILE_STATUS, &status);
        if (status != 0) {
            gl.AttachShader(program, shader);
        } else {
            char log[512] = "";
            gl.GetShaderInfoLog(shader, sizeof(log) - 1, NULL, log);
            debug_printf("hd: shader: %s\n", log);
            ok = false;
        }
        gl.DeleteShader(shader);
    }

    if (ok) {
        GLint status = 0;
        gl.LinkProgram(program);
        gl.GetProgramiv(program, GL_LINK_STATUS, &status);
        ok = status != 0;
    }

    if (!ok) {
        if (program != 0) {
            gl.DeleteProgram(program);
        }
        return 0;
    }

    return program;
}

static void setSamplers(GLuint program, int count)
{
    char name[16];
    gl.UseProgram(program);
    for (int index = 0; index < count; index++) {
        snprintf(name, sizeof(name), "t%d", index);
        gl.Uniform1i(gl.GetUniformLocation(program, name), index);
    }
}

// SDL remembers the state it has set, so everything is put back.
typedef struct GlState {
    GLint program;
    GLint framebuffer;
} GlState;

static void saveState(GlState* state)
{
    SDL_RenderFlush(gHdRenderer);
    gl.GetIntegerv(GL_CURRENT_PROGRAM, &(state->program));
    gl.GetIntegerv(GL_FRAMEBUFFER_BINDING, &(state->framebuffer));
    gl.PushAttrib(GL_ALL_ATTRIB_BITS);
    gl.PushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

    static const GLenum disabled[] = { GL_ALPHA_TEST, GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_DITHER, GL_FRAMEBUFFER_SRGB, GL_STENCIL_TEST };
    for (int index = 0; index < (int)(sizeof(disabled) / sizeof(disabled[0])); index++) {
        gl.Disable(disabled[index]);
    }
    gl.Enable(GL_SCISSOR_TEST);
}

// Errors are kept until somebody asks for them.
static bool hasErrors(const char* place)
{
    bool found = false;
    for (int index = 0; index < 16; index++) {
        GLenum error = gl.GetError();
        if (error == GL_NO_ERROR) {
            break;
        }
        debug_printf("hd: error %x, %s\n", error, place);
        found = true;
    }
    return found;
}

static void restoreState(const GlState* state)
{
    // Attributes include the buffer to draw to, it belongs to this framebuffer.
    gl.BindFramebuffer(GL_FRAMEBUFFER, state->framebuffer);
    gl.PopClientAttrib();
    gl.PopAttrib();
    gl.UseProgram(state->program);
}

static void setupTexture(GLuint texture, GLint internalFormat, int width, int height, GLenum type)
{
    gl.BindTexture(GL_TEXTURE_2D, texture);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.TexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, GL_RGBA, type, NULL);
}

// Prepares textures for the picture of this size.
static bool resize(int width, int height)
{
    if (gHdResult != NULL && gHdWidth == width && gHdHeight == height) {
        return true;
    }

    if (gHdResult != NULL) {
        SDL_DestroyTexture(gHdResult);
    }
    gHdWidth = width;
    gHdHeight = height;
    gHdPicture.clear();

    gHdResult = SDL_CreateTexture(gHdRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width * HD_SCALE, height * HD_SCALE);
    if (gHdResult == NULL) {
        return false;
    }
    SDL_SetTextureScaleMode(gHdResult, SDL_ScaleModeLinear);

    float textureWidth = 0.0f;
    float textureHeight = 0.0f;
    GLint resultTexture = 0;
    if (SDL_GL_BindTexture(gHdResult, &textureWidth, &textureHeight) != 0) {
        return false;
    }
    gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &resultTexture);
    SDL_GL_UnbindTexture(gHdResult);
    if (resultTexture == 0 || textureWidth != 1.0f || textureHeight != 1.0f) {
        return false;
    }

    GlState state;
    saveState(&state);
    hasErrors("before");

    bool ok = true;
    if (width > gHdAllocatedWidth || height > gHdAllocatedHeight) {
        gHdAllocatedWidth = std::max(gHdAllocatedWidth, width);
        gHdAllocatedHeight = std::max(gHdAllocatedHeight, height);

        gl.ActiveTexture(GL_TEXTURE0);
        setupTexture(gHdPictureTexture, GL_RGBA8, gHdAllocatedWidth, gHdAllocatedHeight, GL_UNSIGNED_BYTE);

        GLenum buffers[HD_MAX_TEXTURES];
        for (int index = 0; index < HD_MAX_TEXTURES; index++) {
            buffers[index] = GL_COLOR_ATTACHMENT0 + index;
        }

        for (int index = 0; index < HD_LAYERS; index++) {
            HdPass* pass = &(gHdPasses[index]);
            gl.BindFramebuffer(GL_FRAMEBUFFER, pass->framebuffer);
            for (int texture = 0; texture < pass->texturesLength; texture++) {
                setupTexture(pass->textures[texture], GL_RGBA16F, gHdAllocatedWidth + HD_GROWTH * 2, gHdAllocatedHeight + HD_GROWTH * 2, GL_FLOAT);
                gl.FramebufferTexture2D(GL_FRAMEBUFFER, buffers[texture], GL_TEXTURE_2D, pass->textures[texture], 0);
            }
            gl.DrawBuffers(pass->texturesLength, buffers);
            ok = ok && gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }
    }

    gl.BindFramebuffer(GL_FRAMEBUFFER, gHdLastFramebuffer);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, resultTexture, 0);
    ok = ok && gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    ok = !hasErrors("resize") && ok;

    restoreState(&state);

    if (!ok) {
        debug_printf("hd: no memory for %dx%d\n", width, height);
        SDL_DestroyTexture(gHdResult);
        gHdResult = NULL;
        gHdAllocatedWidth = 0;
        gHdAllocatedHeight = 0;
    }

    return ok;
}

// Draws only the given area.
static void drawArea(int width, int height, int left, int top, int right, int bottom)
{
    gl.Viewport(0, 0, width, height);
    gl.Scissor(left, top, right - left, bottom - top);
    gl.Begin(GL_TRIANGLES);
    gl.Vertex2f(-1.0f, -1.0f);
    gl.Vertex2f(3.0f, -1.0f);
    gl.Vertex2f(-1.0f, 3.0f);
    gl.End();
}

// Calculates the result for the changed area of the picture.
static void runArea(const Uint32* pixels, int pitch, const SDL_Rect* area)
{
    int width = gHdWidth;
    int height = gHdHeight;

    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, gHdPictureTexture);
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, pitch);
    gl.PixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    gl.PixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, area->x, area->y, area->w, area->h, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, pixels + pitch * area->y + area->x);

    int fullWidth = width + HD_GROWTH * 2;
    int fullHeight = height + HD_GROWTH * 2;
    for (int index = 0; index < HD_LAYERS; index++) {
        HdPass* pass = &(gHdPasses[index]);
        if (index != 0) {
            HdPass* previous = &(gHdPasses[index - 1]);
            for (int texture = 0; texture < previous->texturesLength; texture++) {
                gl.ActiveTexture(GL_TEXTURE0 + texture);
                gl.BindTexture(GL_TEXTURE_2D, previous->textures[texture]);
            }
        }
        gl.BindFramebuffer(GL_FRAMEBUFFER, pass->framebuffer);
        gl.UseProgram(pass->program);
        gl.Uniform2i(pass->sizeLocation, width, height);

        // Pixels on the edge of the picture are repeated outside of it.
        int reach = index + 1;
        drawArea(fullWidth,
            fullHeight,
            area->x == 0 ? 0 : std::max(area->x + HD_GROWTH - reach, 0),
            area->y == 0 ? 0 : std::max(area->y + HD_GROWTH - reach, 0),
            area->x + area->w == width ? fullWidth : std::min(area->x + area->w + HD_GROWTH + reach, fullWidth),
            area->y + area->h == height ? fullHeight : std::min(area->y + area->h + HD_GROWTH + reach, fullHeight));
    }

    HdPass* previous = &(gHdPasses[HD_LAYERS - 1]);
    for (int texture = 0; texture < previous->texturesLength; texture++) {
        gl.ActiveTexture(GL_TEXTURE0 + texture);
        gl.BindTexture(GL_TEXTURE_2D, previous->textures[texture]);
    }
    gl.ActiveTexture(GL_TEXTURE0 + HD_LAST_TEXTURES);
    gl.BindTexture(GL_TEXTURE_2D, gHdPictureTexture);
    gl.BindFramebuffer(GL_FRAMEBUFFER, gHdLastFramebuffer);
    gl.UseProgram(gHdLastProgram);
    gl.Uniform2i(gl.GetUniformLocation(gHdLastProgram, "size"), width, height);
    gl.Uniform1i(gHdLastMaskLocation, gHdMask ? 1 : 0);
    drawArea(width * HD_SCALE,
        height * HD_SCALE,
        std::max(area->x - HD_LAYERS, 0) * HD_SCALE,
        std::max(area->y - HD_LAYERS, 0) * HD_SCALE,
        std::min(area->x + area->w + HD_LAYERS, width) * HD_SCALE,
        std::min(area->y + area->h + HD_LAYERS, height) * HD_SCALE);
}

static bool run(const Uint32* pixels, int pitch, const std::vector<SDL_Rect>& areas)
{
    GlState state;
    saveState(&state);
    hasErrors("before");

    for (size_t index = 0; index < areas.size(); index++) {
        runArea(pixels, pitch, &(areas[index]));
    }

    bool ok = !hasErrors("run");
    restoreState(&state);
    return ok;
}

// The same calculations without the video card.
static void runReference(const std::vector<Uint32>& pixels, int width, int height, std::vector<float>* result)
{
    int currentWidth = width + HD_LAYERS * 2;
    int currentHeight = height + HD_LAYERS * 2;
    std::vector<float> current(currentWidth * currentHeight * 3);
    for (int y = 0; y < currentHeight; y++) {
        int srcY = std::min(std::max(y - HD_LAYERS, 0), height - 1);
        for (int x = 0; x < currentWidth; x++) {
            int srcX = std::min(std::max(x - HD_LAYERS, 0), width - 1);
            for (int channel = 0; channel < 3; channel++) {
                current[(currentWidth * y + x) * 3 + channel] = ((pixels[width * srcY + srcX] >> (16 - channel * 8)) & 0xFF) / 255.0f;
            }
        }
    }

    for (int index = 0; index < HD_LAYERS; index++) {
        const HdLayer* layer = &(gHdLayers[index]);
        int nextWidth = currentWidth - 2;
        int nextHeight = currentHeight - 2;
        std::vector<float> next(nextWidth * nextHeight * layer->outputs);
        for (int y = 0; y < nextHeight; y++) {
            for (int x = 0; x < nextWidth; x++) {
                for (int output = 0; output < layer->outputs; output++) {
                    float sum = layer->biases[output];
                    for (int input = 0; input < layer->inputs; input++) {
                        const float* weights = layer->weights + (output * layer->inputs + input) * 9;
                        for (int position = 0; position < 9; position++) {
                            sum += weights[position] * current[(currentWidth * (y + position / 3) + x + position % 3) * layer->inputs + input];
                        }
                    }
                    if (layer->slopes != NULL && sum < 0.0f) {
                        sum *= layer->slopes[output];
                    }
                    next[(nextWidth * y + x) * layer->outputs + output] = sum;
                }
            }
        }
        current.swap(next);
        currentWidth = nextWidth;
        currentHeight = nextHeight;
    }

    result->resize(width * height * HD_SCALE * HD_SCALE * 3);
    for (int y = 0; y < height * HD_SCALE; y++) {
        for (int x = 0; x < width * HD_SCALE; x++) {
            int position = (y % HD_SCALE) * HD_SCALE + x % HD_SCALE;
            int srcIndex = width * (y / HD_SCALE) + x / HD_SCALE;
            for (int channel = 0; channel < 3; channel++) {
                float value = ((pixels[srcIndex] >> (16 - channel * 8)) & 0xFF) / 255.0f + current[srcIndex * HD_LAST_CHANNELS + channel * 9 + position];
                (*result)[(width * HD_SCALE * y + x) * 3 + channel] = std::min(std::max(value, 0.0f), 1.0f) * 255.0f;
            }
        }
    }
}

static void fillTestPicture(std::vector<Uint32>* pixels, int width, int height)
{
    unsigned int seed = 12345;
    pixels->resize(width * height);
    for (int index = 0; index < width * height; index++) {
        seed = seed * 1103515245 + 12345;
        (*pixels)[index] = 0xFF000000 | ((seed >> 7) & 0xFFFFFF);
    }
}

// Drivers have bugs, do not trust them.
static bool selfTest()
{
    int width = 20;
    int height = 16;
    std::vector<Uint32> pixels;
    fillTestPicture(&pixels, width, height);

    if (hdEnlarge(pixels.data(), width, width, height, false) == NULL) {
        return false;
    }

    // Changes a part of it to check partial updates too.
    for (int y = 5; y < 9; y++) {
        for (int x = 7; x < 12; x++) {
            pixels[width * y + x] ^= 0xFFFFFF;
        }
    }
    if (hdEnlarge(pixels.data(), width, width, height, false) == NULL) {
        return false;
    }

    std::vector<Uint32> actual(width * height * HD_SCALE * HD_SCALE);
    GlState state;
    saveState(&state);
    hasErrors("before");
    gl.BindFramebuffer(GL_FRAMEBUFFER, gHdLastFramebuffer);
    gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_PACK_ROW_LENGTH, 0);
    gl.ReadPixels(0, 0, width * HD_SCALE, height * HD_SCALE, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, actual.data());
    bool ok = !hasErrors("test");
    restoreState(&state);

    std::vector<float> expected;
    runReference(pixels, width, height, &expected);

    float worst = 0.0f;
    for (size_t index = 0; index < actual.size(); index++) {
        for (int channel = 0; channel < 3; channel++) {
            float difference = fabsf(((actual[index] >> (16 - channel * 8)) & 0xFF) - expected[index * 3 + channel]);
            worst = std::max(worst, difference);
        }
    }
    debug_printf("hd: largest difference %.1f\n", worst);

    return ok && worst < 6.0f;
}

// Returns milliseconds per pixel. Video cards need some time to leave the power
// saving mode, so it's repeated for a while.
static double measure(int width, int height, Uint32 duration)
{
    std::vector<Uint32> pixels;
    fillTestPicture(&pixels, width, height);

    double best = HD_UNAVAILABLE;
    Uint32 begin = SDL_GetTicks();
    for (int attempt = 0; attempt < 3 || SDL_GetTicks() - begin < duration; attempt++) {
        // All pixels are different every time.
        for (size_t index = 0; index < pixels.size(); index++) {
            pixels[index] ^= 0xFFFFFF;
        }
        gl.Finish();
        Uint64 start = SDL_GetPerformanceCounter();
        if (hdEnlarge(pixels.data(), width, width, height, false) == NULL) {
            return HD_UNAVAILABLE;
        }
        gl.Finish();
        double time = (SDL_GetPerformanceCounter() - start) * 1000.0 / SDL_GetPerformanceFrequency();
        if (attempt != 0) {
            best = std::min(best, time / (width * height));
        }
    }
    return best;
}

static bool loadFunctions()
{
    bool ok = true;
#define HD_LOAD_OLD(name)                                                             \
    gl.name = reinterpret_cast<decltype(gl.name)>(SDL_GL_GetProcAddress("gl" #name)); \
    ok = ok && gl.name != NULL;
#define HD_LOAD_NEW(name, type) HD_LOAD_OLD(name)
    HD_OLD_FUNCTIONS(HD_LOAD_OLD)
    HD_NEW_FUNCTIONS(HD_LOAD_NEW)
    return ok;
}

static bool buildAll()
{
    GLint buffers = 0;
    gl.GetIntegerv(GL_MAX_DRAW_BUFFERS, &buffers);
    if (buffers < std::max(HD_TEXTURES, HD_LAST_TEXTURES)) {
        return false;
    }

    loadWeights();

    gl.GenTextures(1, &gHdPictureTexture);
    gl.GenFramebuffers(1, &gHdLastFramebuffer);

    GlState state;
    saveState(&state);

    bool ok = true;
    for (int index = 0; index < HD_LAYERS && ok; index++) {
        HdPass* pass = &(gHdPasses[index]);
        pass->texturesLength = index == HD_LAYERS - 1 ? HD_LAST_TEXTURES : HD_TEXTURES;
        gl.GenFramebuffers(1, &(pass->framebuffer));
        gl.GenTextures(pass->texturesLength, pass->textures);
        pass->program = buildProgram(layerSource(&(gHdLayers[index]), index == 0));
        ok = pass->program != 0;
        if (ok) {
            setSamplers(pass->program, (gHdLayers[index].inputs + 3) / 4);
            pass->sizeLocation = gl.GetUniformLocation(pass->program, "size");
        }
    }

    if (ok) {
        gHdLastProgram = buildProgram(lastSource());
        ok = gHdLastProgram != 0;
    }
    if (ok) {
        setSamplers(gHdLastProgram, HD_LAST_TEXTURES);
        gl.Uniform1i(gl.GetUniformLocation(gHdLastProgram, "picture"), HD_LAST_TEXTURES);
        gHdLastMaskLocation = gl.GetUniformLocation(gHdLastProgram, "mask");
    }

    restoreState(&state);
    return ok;
}

void hdInit(SDL_Renderer* renderer)
{
    if (renderer != NULL && gHdRenderer == renderer) {
        // It's called every time when settings are changed.
        return;
    }

    gHdCostPerPixel = HD_UNAVAILABLE;

    SDL_RendererInfo info;
    if (renderer == NULL || gHdRenderer != NULL || SDL_GetRendererInfo(renderer, &info) != 0 || strcmp(info.name, "opengl") != 0) {
        return;
    }

    if (!loadFunctions()) {
        debug_printf("hd: no OpenGL functions\n");
        return;
    }

    Uint32 start = SDL_GetTicks();
    gHdRenderer = renderer;
    SDL_RenderFlush(renderer);

    const char* version = (const char*)gl.GetString(GL_VERSION);
    debug_printf("hd: %s, %s\n", (const char*)gl.GetString(GL_RENDERER), version);
    if (version == NULL || atoi(version) < 3 || !buildAll() || !selfTest()) {
        debug_printf("hd: not available\n");
        hdExit();
        return;
    }

#ifdef FALLOUT_SELFTEST
    // Software OpenGL is way too slow.
    if (getenv("HD_FORCE") != NULL) {
        gHdCostPerPixel = 1e-9;
        return;
    }
#endif

    double cost = measure(96, 54, 0);
    if (cost * 96 * 54 < 20.0) {
        cost = measure(640, 360, 400);
    }
    debug_printf("hd: %.1f ms for 960x540, prepared in %d ms\n", cost * 960 * 540, (int)(SDL_GetTicks() - start));
    gHdCostPerPixel = cost;

    if (hdGetCost(432, 320) > 40.0) {
        // Not enough even for movies, free the memory.
        hdExit();
    }
}

// Large changes in a row, like when the map is scrolled.
static Uint64 gHdLargeChangeTime = 0;
static int gHdLargeChanges = 0;
static double gHdLargeChangesSum = 0.0;
static double gHdLargeChangesWorst = 0.0;

static int gHdLargeChangesWidth = 0;
static int gHdLargeChangesHeight = 0;

static void reportLargeChanges()
{
    if (gHdLargeChanges >= 10) {
        debug_printf("hd: %dx%d, %d large changes in a row, %.1f ms on average, %.1f ms at worst\n",
            gHdLargeChangesWidth, gHdLargeChangesHeight, gHdLargeChanges, gHdLargeChangesSum / gHdLargeChanges, gHdLargeChangesWorst);
    }
    gHdLargeChangeTime = 0;
    gHdLargeChanges = 0;
    gHdLargeChangesSum = 0.0;
    gHdLargeChangesWorst = 0.0;
}

static void countLargeChange(int width, int height)
{
    if (width != gHdLargeChangesWidth || height != gHdLargeChangesHeight) {
        reportLargeChanges();
        gHdLargeChangesWidth = width;
        gHdLargeChangesHeight = height;
    }

    Uint64 now = SDL_GetPerformanceCounter();
    double interval = (now - gHdLargeChangeTime) * 1000.0 / SDL_GetPerformanceFrequency();
    if (gHdLargeChangeTime != 0 && interval < 200.0) {
        gHdLargeChanges++;
        gHdLargeChangesSum += interval;
        gHdLargeChangesWorst = std::max(gHdLargeChangesWorst, interval);
    }
    gHdLargeChangeTime = now;
}

void hdExit()
{
    reportLargeChanges();

    gHdCostPerPixel = HD_UNAVAILABLE;

    if (gHdRenderer == NULL) {
        return;
    }

    if (gHdResult != NULL) {
        SDL_DestroyTexture(gHdResult);
        gHdResult = NULL;
    }

    for (int index = 0; index < HD_LAYERS; index++) {
        HdPass* pass = &(gHdPasses[index]);
        if (pass->program != 0) {
            gl.DeleteProgram(pass->program);
        }
        if (pass->framebuffer != 0) {
            gl.DeleteFramebuffers(1, &(pass->framebuffer));
        }
        if (pass->texturesLength != 0) {
            gl.DeleteTextures(pass->texturesLength, pass->textures);
        }
        memset(pass, 0, sizeof(*pass));
    }

    if (gHdLastProgram != 0) {
        gl.DeleteProgram(gHdLastProgram);
        gHdLastProgram = 0;
    }
    if (gHdLastFramebuffer != 0) {
        gl.DeleteFramebuffers(1, &gHdLastFramebuffer);
        gHdLastFramebuffer = 0;
    }
    if (gHdPictureTexture != 0) {
        gl.DeleteTextures(1, &gHdPictureTexture);
        gHdPictureTexture = 0;
    }

    gHdAllocatedWidth = 0;
    gHdAllocatedHeight = 0;
    gHdWidth = 0;
    gHdHeight = 0;
    gHdPicture.clear();
    gHdRenderer = NULL;
}

double hdGetCost(int width, int height)
{
    return gHdRenderer != NULL ? gHdCostPerPixel * width * height : HD_UNAVAILABLE;
}

// Approximate time for the area, in pixels.
static int areaCost(const SDL_Rect* area)
{
    return (area->w + HD_LAYERS * 2) * (area->h + HD_LAYERS * 2) + 4000;
}

// Adds the area to the list. Areas are joined when it's not slower than doing
// them one by one.
static void addArea(std::vector<SDL_Rect>& areas, SDL_Rect area)
{
    const size_t maxLength = 16;
    while (true) {
        size_t best = areas.size();
        int bestDifference = 0;
        SDL_Rect bestJoined = area;
        for (size_t index = 0; index < areas.size(); index++) {
            SDL_Rect joined;
            SDL_UnionRect(&area, &(areas[index]), &joined);
            int difference = areaCost(&joined) - areaCost(&area) - areaCost(&(areas[index]));
            if (best == areas.size() || difference < bestDifference) {
                best = index;
                bestDifference = difference;
                bestJoined = joined;
            }
        }

        if (best == areas.size() || (bestDifference > 0 && areas.size() < maxLength)) {
            areas.push_back(area);
            return;
        }

        area = bestJoined;
        areas.erase(areas.begin() + best);
    }
}

// Finds what is different from the previous picture.
static void findChanges(const Uint32* pixels, int pitch, int width, int height, std::vector<SDL_Rect>& areas)
{
    const int size = 32;
    int columns = (width + size - 1) / size;
    static std::vector<SDL_Rect> tiles;
    for (int top = 0; top < height; top += size) {
        SDL_Rect empty = { 0, 0, 0, 0 };
        tiles.assign(columns, empty);
        bool hasChanges = false;
        for (int y = top; y < std::min(top + size, height); y++) {
            const Uint32* before = &(gHdPicture[width * y]);
            const Uint32* now = pixels + pitch * y;
            if (memcmp(before, now, width * 4) == 0) {
                continue;
            }

            hasChanges = true;
            for (int column = 0; column < columns; column++) {
                int left = column * size;
                int right = std::min(left + size, width);
                if (memcmp(before + left, now + left, (right - left) * 4) == 0) {
                    continue;
                }
                while (before[left] == now[left]) {
                    left++;
                }
                while (before[right - 1] == now[right - 1]) {
                    right--;
                }
                SDL_Rect row = { left, y, right - left, 1 };
                if (tiles[column].h == 0) {
                    tiles[column] = row;
                } else {
                    SDL_UnionRect(&(tiles[column]), &row, &(tiles[column]));
                }
            }
        }

        if (!hasChanges) {
            continue;
        }

        SDL_Rect area = empty;
        for (int column = 0; column < columns; column++) {
            if (tiles[column].h == 0) {
                if (area.h != 0) {
                    addArea(areas, area);
                    area = empty;
                }
            } else if (area.h == 0) {
                area = tiles[column];
            } else {
                SDL_UnionRect(&area, &(tiles[column]), &area);
            }
        }
        if (area.h != 0) {
            addArea(areas, area);
        }
    }
}

SDL_Texture* hdEnlarge(const Uint32* pixels, int pitch, int width, int height, bool mask)
{
    if (gHdRenderer == NULL || width <= 0 || height <= 0 || !resize(width, height)) {
        return NULL;
    }

    static std::vector<SDL_Rect> areas;
    areas.clear();
    if (gHdPicture.size() == (size_t)(width * height) && gHdMask == mask) {
        findChanges(pixels, pitch, width, height, areas);
        if (areas.empty()) {
            return gHdResult;
        }
    } else {
        gHdPicture.resize(width * height);
        gHdMask = mask;
        SDL_Rect whole = { 0, 0, width, height };
        areas.push_back(whole);
    }

    int total = 0;
    for (size_t index = 0; index < areas.size(); index++) {
        const SDL_Rect* area = &(areas[index]);
        total += area->w * area->h;
        for (int y = area->y; y < area->y + area->h; y++) {
            memcpy(&(gHdPicture[width * y + area->x]), pixels + pitch * y + area->x, area->w * 4);
        }
    }

    if (total * 2 > width * height) {
        countLargeChange(width, height);
    }

    if (!run(pixels, pitch, areas)) {
        debug_printf("hd: failed\n");
        hdExit();
        return NULL;
    }

    return gHdResult;
}

} // namespace fallout
