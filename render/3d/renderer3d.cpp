#include "render/3d/renderer3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "raymath.h"
#include "render/floor_paint.hpp"
#include "rlgl.h"

namespace ff::view3d {

namespace {

constexpr int kSteadyFrames = 10;
constexpr float kNearest = 0.12f;
constexpr float kHighestThing = 4.7f;  // the ceiling
constexpr int kGlowMapSize = 128;  // pixels, square
constexpr std::size_t kMaxLamps = 16;  // the same number as in assets/shaders/scene.fs

struct QualitySettings {
    float scale;        // size of the 3D picture compared to the window
    int maxHeight;      // but never higher than this many pixels
    int shadowSize;
    int shadowSamples;
    int occlusionSamples;  // 0 = off
    std::size_t lamps;
};

QualitySettings settingsOf(Quality quality) {
    switch (quality) {
        case Quality::Lowest: return {0.5f, 540, 1024, 4, 0, 4};
        case Quality::Low:    return {0.75f, 720, 1024, 4, 0, 6};
        case Quality::Medium: return {1.0f, 1200, 2048, 8, 10, 12};
        case Quality::High:   return {1.5f, 2000, 4096, 16, 16, kMaxLamps};
    }
    return {1.0f, 1200, 2048, 8, 10, 12};
}

const Mesh3D& sharpMesh() {
    static const Mesh3D mesh = plainBoxMesh();
    return mesh;
}

void clearTarget(const Target& target) {
    rlEnableFramebuffer(target.framebuffer);
    rlViewport(0, 0, target.width, target.height);
    rlClearColor(0, 0, 0, 0);
    rlClearScreenBuffers();
}

}  // namespace

Renderer3D::Batches::Batches() : sharpBox(sharpMesh()), roundBox(boxMesh(), &sharpMesh()) {}

void Renderer3D::Batches::upload(const ShapeLists& shapes) {
    std::vector<Instance> sharp;
    std::vector<Instance> round;
    for (const Instance& box : shapes.boxes) {
        (box.size[3] > 0 ? round : sharp).push_back(box);
    }
    sharpBox.upload(sharp);
    roundBox.upload(round);
    cylinder.upload(shapes.cylinders);
    sphere.upload(shapes.spheres);
    cone.upload(shapes.cones);
    bolt.upload(shapes.bolts);
}

void Renderer3D::Batches::draw(int roundedLocation, bool detailed) const {
    sharpBox.draw(roundedLocation, detailed);
    roundBox.draw(roundedLocation, detailed);
    cylinder.draw(roundedLocation, detailed);
    sphere.draw(roundedLocation, detailed);
    cone.draw(roundedLocation, detailed);
    bolt.draw(roundedLocation, detailed);
}

Renderer3D::Renderer3D()
    : sceneShader_(loadShaderPair("scene.vs", "scene.fs")),
      shadowShader_(loadShaderPair("scene.vs", "shadow.fs")),
      occlusionShader_(loadShaderPair("quad.vs", "occlusion.fs")),
      blurShader_(loadShaderPair("quad.vs", "blur.fs")),
      finalShader_(loadShaderPair("quad.vs", "final.fs")),
      smoothShader_(loadShaderPair("quad.vs", "smooth.fs")),
      glowPixels_(kGlowMapSize * kGlowMapSize * 4, 0) {
    loadNoise();
    loadWords();
    glowMap_ = rlLoadTexture(glowPixels_.data(), kGlowMapSize, kGlowMapSize,
                             RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    rlTextureParameters(glowMap_, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
    rlTextureParameters(glowMap_, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
    rlTextureParameters(glowMap_, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
    rlTextureParameters(glowMap_, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
}

Renderer3D::~Renderer3D() {
    freeTargets();
    freeTarget(stillShadow_);
    freeTarget(shadow_);
    rlUnloadTexture(glowMap_);
    rlUnloadTexture(noise_);
    UnloadTexture(words_);
    for (const Shader& shader : {sceneShader_, shadowShader_, occlusionShader_, blurShader_,
                                 finalShader_, smoothShader_}) {
        UnloadShader(shader);
    }
}

void Renderer3D::setQuality(Quality quality) {
    targetsStale_ = targetsStale_ || quality != quality_;
    quality_ = quality;
}

void Renderer3D::makeShadowTargets() {
    const int size = settingsOf(quality_).shadowSize;
    for (Target* target : {&stillShadow_, &shadow_}) {
        freeTarget(*target);
        *target = makeTarget(size, size, ColourFormat::Rgba8, true);
    }
    stillShadowStale_ = true;
}

void Renderer3D::freeTargets() {
    for (Target* target : {&scene_, &occlusion_[0], &occlusion_[1], &glowNear_[0],
                           &glowNear_[1], &glowWide_[0], &glowWide_[1], &final_}) {
        freeTarget(*target);
    }
}

// Making new targets takes longer than a frame may, and while you drag the edge of the window its
// size changes every frame. So that waits until the size has stayed the same for a moment. Until
// then the old picture is stretched a little.
void Renderer3D::resize(int width, int height) {
    steadyFrames_ = width == outputWidth_ && height == outputHeight_ ? steadyFrames_ + 1 : 0;
    outputWidth_ = width;
    outputHeight_ = height;
    const bool first = scene_.framebuffer == 0;
    const bool resized = width != builtWidth_ || height != builtHeight_;
    if (!first && !targetsStale_ && !(resized && steadyFrames_ >= kSteadyFrames)) {
        return;
    }
    builtWidth_ = width;
    builtHeight_ = height;
    if (targetsStale_) {
        makeShadowTargets();  // their size only depends on the quality
        targetsStale_ = false;
    }
    freeTargets();

    const QualitySettings settings = settingsOf(quality_);
    const float scale = std::min(settings.scale, static_cast<float>(settings.maxHeight) / height);
    const int w = std::max(16, static_cast<int>(width * scale));
    const int h = std::max(16, static_cast<int>(height * scale));
    scene_ = makeTarget(w, h, ColourFormat::Rgba16f, true);
    final_ = makeTarget(w, h, ColourFormat::Rgba8, false);
    for (int i = 0; i < 2; ++i) {
        occlusion_[i] = makeTarget(w / 2, h / 2, ColourFormat::Rgba8, false);
        glowNear_[i] = makeTarget(w / 4, h / 4, ColourFormat::Rgba16f, false);
        glowWide_[i] = makeTarget(w / 16, h / 16, ColourFormat::Rgba16f, false);
    }
}

// Cloudy noise for the concrete and the cardboard, made once instead of again for every pixel. It
// repeats without a seam. Red is four sizes of clouds on top of each other, green is fine grain.
void Renderer3D::loadNoise() {
    constexpr int kSize = 512;
    const auto hash = [](int x, int y, int salt) {
        std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                          static_cast<std::uint32_t>(y) * 668265263u +
                          static_cast<std::uint32_t>(salt) * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
    };
    const auto smooth = [&](int px, int py, int cells) {
        const float x = (px + 0.5f) * cells / kSize;
        const float y = (py + 0.5f) * cells / kSize;
        const int ix = static_cast<int>(x);
        const int iy = static_cast<int>(y);
        const float fx = (x - ix) * (x - ix) * (3 - 2 * (x - ix));
        const float fy = (y - iy) * (y - iy) * (3 - 2 * (y - iy));
        const auto corner = [&](int dx, int dy) {
            return hash((ix + dx) % cells, (iy + dy) % cells, cells);
        };
        return Lerp(Lerp(corner(0, 0), corner(1, 0), fx), Lerp(corner(0, 1), corner(1, 1), fx), fy);
    };
    std::vector<unsigned char> pixels(kSize * kSize * 4, 255);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            float clouds = 0;
            for (int octave = 0; octave < 4; ++octave) {
                clouds += smooth(x, y, 16 << octave) / static_cast<float>(2 << octave);
            }
            unsigned char* pixel = &pixels[static_cast<std::size_t>(y * kSize + x) * 4];
            pixel[0] = static_cast<unsigned char>(clouds * 255);
            pixel[1] = static_cast<unsigned char>(smooth(x, y, 64) * 255);
        }
    }
    noise_ = rlLoadTexture(pixels.data(), kSize, kSize, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
    int mipmaps = 1;  // smaller versions for far away
    rlGenTextureMipmaps(noise_, kSize, kSize, RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, &mipmaps);
    rlTextureParameters(noise_, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_MIP_LINEAR);
    rlTextureParameters(noise_, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
    rlTextureParameters(noise_, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_REPEAT);
    rlTextureParameters(noise_, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_REPEAT);
}

// The words on the floor, as a picture. With smaller copies (mipmaps), so they don't shimmer from far.
void Renderer3D::loadWords() {
    constexpr int kSize = 128;
    int count = 0;
    int* letters = LoadCodepoints(kDropOffWords, &count);
    // Without the file, raylib gives its own font.
    const Font font = LoadFontEx("assets/fonts/JetBrainsMono-Bold.ttf", kSize, letters, count);
    UnloadCodepoints(letters);
    Image picture = ImageTextEx(font, kDropOffWords, kSize, 0, WHITE);
    ImageFormat(&picture, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    lengthOfWords_ = static_cast<float>(picture.width) / static_cast<float>(picture.height);
    words_ = LoadTextureFromImage(picture);
    GenTextureMipmaps(&words_);
    SetTextureFilter(words_, TEXTURE_FILTER_ANISOTROPIC_8X);
    SetTextureWrap(words_, TEXTURE_WRAP_CLAMP);
    UnloadImage(picture);
    UnloadFont(font);
}

// Racks and boxes hardly ever change, so their shadows are kept. Each frame only adds the robots.
void Renderer3D::updateShadows(const Matrix& sunView) {
    setMatrix(shadowShader_, "uViewProjection", sunView);
    const int rounded = GetShaderLocation(shadowShader_, "uRounded");
    if (stillShadowStale_) {
        stillShadowStale_ = false;
        clearTarget(stillShadow_);
        rlEnableShader(shadowShader_.id);
        fixed_.draw(rounded, false);
        stock_.draw(rounded, false);
    }
    clearTarget(shadow_);
    copyDepth(stillShadow_, shadow_);
    rlEnableFramebuffer(shadow_.framebuffer);
    rlEnableShader(shadowShader_.id);
    moving_.draw(rounded, false);
}

// Paints every glow as a soft spot on a small picture of the floor. One texture lookup per pixel
// then gives the light of any number of orders and robots.
void Renderer3D::updateGlowMap(const Scene& scene) {
    static std::vector<float> light;
    light.assign(kGlowMapSize * kGlowMapSize * 3, 0.0f);
    const float perColumn = static_cast<float>(kGlowMapSize) / (scene.columns() + 4);
    const float perRow = static_cast<float>(kGlowMapSize) / (scene.rows() + 4);
    for (const Glow& glow : scene.glows) {
        const float x = kGlowMapSize / 2.0f + glow.x * perColumn;
        const float y = kGlowMapSize / 2.0f + glow.z * perRow;
        const float rx = glow.radius * perColumn;
        const float ry = glow.radius * perRow;
        const float colour[3] = {std::pow(glow.colour.r / 255.0f, 2.2f),
                                 std::pow(glow.colour.g / 255.0f, 2.2f),
                                 std::pow(glow.colour.b / 255.0f, 2.2f)};
        for (int py = std::max(0, static_cast<int>(y - ry));
             py <= std::min(kGlowMapSize - 1, static_cast<int>(y + ry)); ++py) {
            for (int px = std::max(0, static_cast<int>(x - rx));
                 px <= std::min(kGlowMapSize - 1, static_cast<int>(x + rx)); ++px) {
                const float dx = (px + 0.5f - x) / rx;
                const float dy = (py + 0.5f - y) / ry;
                const float falloff = 1 - (dx * dx + dy * dy);
                if (falloff <= 0) {
                    continue;
                }
                float* pixel = &light[static_cast<std::size_t>(py * kGlowMapSize + px) * 3];
                const float power = falloff * falloff * glow.power;
                for (int c = 0; c < 3; ++c) {
                    pixel[c] += power * colour[c];
                }
            }
        }
    }
    // Stored as a square root, which leaves more steps for dim light. The shader squares it.
    for (std::size_t i = 0; i < light.size() / 3; ++i) {
        for (std::size_t c = 0; c < 3; ++c) {
            glowPixels_[i * 4 + c] = static_cast<unsigned char>(
                std::sqrt(std::min(1.0f, light[i * 3 + c])) * 255.0f);
        }
    }
    rlUpdateTexture(glowMap_, 0, 0, kGlowMapSize, kGlowMapSize,
                    RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, glowPixels_.data());
}

void Renderer3D::draw(Scene& scene, const Look& look, const View& view, int x, int y, int width,
                      int height) {
    if (width < 1 || height < 1) {
        return;
    }
    rlDrawRenderBatchActive();  // raylib collects 2D drawing; finish that first
    resize(width, height);
    const QualitySettings settings = settingsOf(quality_);

    if (scene.fixedChanged) {
        fixed_.upload(scene.fixed);
        scene.fixedChanged = false;
        stillShadowStale_ = true;
    }
    if (scene.stockChanged) {
        stock_.upload(scene.stock);
        scene.stockChanged = false;
        stillShadowStale_ = true;
    }
    moving_.upload(scene.moving);
    walls_.upload(scene.walls);
    if (look.glowPower > 0) {
        updateGlowMap(scene);
    }

    const float aspect = static_cast<float>(width) / height;
    const bool straightDown =
        std::hypot(view.eye.x - view.target.x, view.eye.z - view.target.z) < 0.001f;
    const Matrix toCamera = MatrixLookAt(view.eye, view.target,
                                         straightDown ? Vector3{0, 0, -1} : Vector3{0, 1, 0});
    // Nothing nearer than this is drawn. From high up nothing is near, and a bigger number there
    // tells the paint on the floor better apart from the floor itself.
    const float near = std::max(kNearest, (view.eye.y - kHighestThing) * 0.6f);
    const float far = std::max(250.0f, Vector3Distance(view.eye, view.target) * 2.5f);
    const Matrix projection = MatrixPerspective(view.fovDegrees * DEG2RAD, aspect, near, far);
    const Matrix viewProjection = MatrixMultiply(toCamera, projection);
    viewProjection_ = viewProjection;
    inverse_ = MatrixInvert(viewProjection);
    eye_ = view.eye;

    // The sun sees the whole warehouse, in parallel.
    const float reach = std::hypot(static_cast<float>(scene.columns()),
                                   static_cast<float>(scene.rows())) / 2 + 2;
    const Matrix sunView =
        MatrixMultiply(MatrixLookAt(Vector3Scale(look.sunDirection, reach * 2), {0, 0, 0}, {0, 1, 0}),
                       MatrixOrtho(-reach, reach, -reach, reach, reach * 0.5, reach * 3.5));

    rlDisableColorBlend();
    rlEnableDepthTest();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();

    // 1. Shadow map: how far the sun can see.
    if (!Vector3Equals(shadowSun_, look.sunDirection)) {
        shadowSun_ = look.sunDirection;
        stillShadowStale_ = true;
    }
    updateShadows(sunView);

    // 2. The scene.
    // Far away, a rounded edge is smaller than a pixel.
    const bool detailed = Vector3Distance(view.eye, view.target) < 22;
    const auto drawAll = [&](int rounded) {
        for (const Batches* batches : {&moving_, &stock_, &fixed_, &walls_}) {
            batches->draw(rounded, detailed);
        }
    };
    clearTarget(scene_);
    // First only how far everything is. Then the expensive lighting runs just once per pixel, for
    // what is in front.
    rlColorMask(false, false, false, false);
    setMatrix(shadowShader_, "uViewProjection", viewProjection);
    rlEnableShader(shadowShader_.id);
    drawAll(GetShaderLocation(shadowShader_, "uRounded"));
    rlColorMask(true, true, true, true);

    setMatrix(sceneShader_, "uViewProjection", viewProjection);
    setMatrix(sceneShader_, "uShadowMatrix", sunView);
    setVec3(sceneShader_, "uEye", view.eye);
    setVec3(sceneShader_, "uSunDirection", look.sunDirection);
    setVec3(sceneShader_, "uSun", look.sun);
    setVec3(sceneShader_, "uSky", look.sky);
    setVec3(sceneShader_, "uGround", look.ground);
    setVec3(sceneShader_, "uFog", look.fog);
    // A bigger map is seen from further away, and that should not make it foggier.
    const float farther = std::max(1.0f, std::max(scene.columns(), scene.rows()) / 30.0f);
    setFloat(sceneShader_, "uFogDensity", look.fogDensity / farther);
    setInt(sceneShader_, "uShadowSamples", settings.shadowSamples);
    setFloat(sceneShader_, "uShadowTexel", 0.03f / reach);
    setVec2(sceneShader_, "uGlowSize", scene.columns() + 4.0f, scene.rows() + 4.0f);
    setFloat(sceneShader_, "uGlowPower", look.glowPower);

    // The shader can handle a few headlights, so take the ones closest to what we look at.
    std::vector<Lamp> lamps = scene.lamps;
    const auto closer = [&](const Lamp& a, const Lamp& b) {
        return Vector3DistanceSqr(a.position, view.target) <
               Vector3DistanceSqr(b.position, view.target);
    };
    std::sort(lamps.begin(), lamps.end(), closer);
    lamps.resize(std::min(lamps.size(), settings.lamps));
    setInt(sceneShader_, "uLamps", static_cast<int>(lamps.size()));
    if (!lamps.empty()) {
        std::vector<Vector4> positions;
        std::vector<Vector4> directions;
        for (const Lamp& lamp : lamps) {
            positions.push_back({lamp.position.x, lamp.position.y, lamp.position.z, 9});
            directions.push_back({lamp.direction.x, lamp.direction.y, lamp.direction.z, 0.86f});
        }
        const int count = static_cast<int>(lamps.size());
        SetShaderValueV(sceneShader_, GetShaderLocation(sceneShader_, "uLampPosition"),
                        positions.data(), SHADER_UNIFORM_VEC4, count);
        SetShaderValueV(sceneShader_, GetShaderLocation(sceneShader_, "uLampDirection"),
                        directions.data(), SHADER_UNIFORM_VEC4, count);
        setVec3(sceneShader_, "uLampColour", {12, 10, 7});
    }
    setTexture(sceneShader_, "uShadowMap", 0, shadow_.depth);
    setTexture(sceneShader_, "uGlowMap", 1, glowMap_);
    setTexture(sceneShader_, "uNoise", 2, noise_);
    setTexture(sceneShader_, "uWords", 3, words_.id);
    setVec3(sceneShader_, "uWordsColour", {look.zoneMark.r / 255.0f, look.zoneMark.g / 255.0f, look.zoneMark.b / 255.0f});
    drawAll(GetShaderLocation(sceneShader_, "uRounded"));

    // 3. Passes over the finished picture.
    rlDisableDepthTest();
    rlDisableBackfaceCulling();
    const auto blur = [&](const Target& from, const Target& to, int radius, float threshold,
                          float x, float y) {
        setInt(blurShader_, "uRadius", radius);
        setFloat(blurShader_, "uThreshold", threshold);
        setVec2(blurShader_, "uStep", x, y);
        setTexture(blurShader_, "uPicture", 0, from.colour);
        fullPass(blurShader_, to);
    };
    if (settings.occlusionSamples > 0) {
        setMatrix(occlusionShader_, "uViewProjection", viewProjection);
        setMatrix(occlusionShader_, "uInverse", inverse_);
        setVec2(occlusionShader_, "uPixel", 1.0f / occlusion_[0].width, 1.0f / occlusion_[0].height);
        setFloat(occlusionShader_, "uSlack", 0.000002f * near / kNearest);
        setInt(occlusionShader_, "uSamples", settings.occlusionSamples);
        setTexture(occlusionShader_, "uDepth", 0, scene_.depth);
        fullPass(occlusionShader_, occlusion_[0]);
        blur(occlusion_[0], occlusion_[1], 4, 0, 1.0f / occlusion_[0].width, 0);
        blur(occlusion_[1], occlusion_[0], 4, 0, 0, 1.0f / occlusion_[0].height);
    }
    // Bright spots bleed into their surroundings: a tight glow and a wide one.
    blur(scene_, glowNear_[0], 8, 1.1f, 1.0f / glowNear_[0].width, 0);
    blur(glowNear_[0], glowNear_[1], 8, 0, 0, 1.0f / glowNear_[0].height);
    blur(glowNear_[1], glowWide_[0], 8, 0, 1.0f / glowWide_[0].width, 0);
    blur(glowWide_[0], glowWide_[1], 8, 0, 0, 1.0f / glowWide_[0].height);

    setFloat(finalShader_, "uOcclusionPower", settings.occlusionSamples > 0 ? 0.9f : 0.0f);
    setFloat(finalShader_, "uGlow", look.glow);
    setFloat(finalShader_, "uExposure", look.exposure);
    setFloat(finalShader_, "uVignette", look.vignette);
    setVec3(finalShader_, "uBackdropTop", look.backdropTop);
    setVec3(finalShader_, "uBackdropBottom", look.backdropBottom);
    setTexture(finalShader_, "uScene", 0, scene_.colour);
    setTexture(finalShader_, "uDepth", 1, scene_.depth);
    setTexture(finalShader_, "uOcclusion", 2, occlusion_[0].colour);
    setTexture(finalShader_, "uGlowNear", 3, glowNear_[1].colour);
    setTexture(finalShader_, "uGlowWide", 4, glowWide_[1].colour);
    fullPass(finalShader_, final_);

    // 4. Into the window.
    setVec2(smoothShader_, "uPixel", 1.0f / final_.width, 1.0f / final_.height);
    setTexture(smoothShader_, "uPicture", 0, final_.colour);
    Target window;
    window.width = width;
    window.height = height;
    fullPass(smoothShader_, window, x, y);

    // Leave everything as raylib expects it.
    for (int slot = 4; slot >= 0; --slot) {
        rlActiveTextureSlot(slot);
        rlDisableTexture();
    }
    rlDisableShader();
    rlEnableBackfaceCulling();
    rlEnableColorBlend();
    rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
}

Ray Renderer3D::rayThrough(Vector2 point) const {
    // The point on the far side of the view, brought back from screen to world.
    const Quaternion far = QuaternionTransform(
        {point.x * 2 - 1, 1 - point.y * 2, 0.9f, 1}, inverse_);
    const Vector3 at{far.x / far.w, far.y / far.w, far.z / far.w};
    return {eye_, Vector3Normalize(Vector3Subtract(at, eye_))};
}

std::optional<Vector2> Renderer3D::pointOf(Vector3 place) const {
    const Quaternion at = QuaternionTransform({place.x, place.y, place.z, 1}, viewProjection_);
    if (at.w <= 0) {
        return std::nullopt;
    }
    return Vector2{(at.x / at.w + 1) / 2, (1 - at.y / at.w) / 2};
}

}  // namespace ff::view3d
