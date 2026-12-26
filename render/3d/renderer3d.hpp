#pragma once

#include <optional>
#include <vector>

#include "render/3d/camera_rig.hpp"
#include "render/3d/gpu.hpp"
#include "render/3d/look.hpp"
#include "render/3d/scene.hpp"

namespace ff::view3d {

enum class Quality { Lowest, Low, Medium, High };

// Draws a Scene. Each frame: the shadow map, the scene, darker corners, glow, and the final mix.
class Renderer3D {
public:
    Renderer3D();  // only while the window is open
    ~Renderer3D();
    Renderer3D(const Renderer3D&) = delete;
    Renderer3D& operator=(const Renderer3D&) = delete;

    void setQuality(Quality quality);

    // Fills a part of the window: x and y are its bottom left corner, all in real screen pixels.
    void draw(Scene& scene, const Look& look, const View& view, int x, int y, int width, int height);

    // How long the words on the floor are when they are 1 high.
    float lengthOfWords() const { return lengthOfWords_; }

    // From the last draw(): the ray under a point, with (0, 0) top left and (1, 1) bottom right.
    Ray rayThrough(Vector2 point) const;
    // And back: where a place in the warehouse is in the picture. No value: behind the camera.
    std::optional<Vector2> pointOf(Vector3 place) const;

private:
    struct Batches {
        Batches();
        Batch sharpBox;  // boxes without rounded edges
        Batch roundBox;
        Batch cylinder{cylinderMesh(18)};
        Batch sphere{sphereMesh()};
        Batch cone{coneMesh(18)};
        Batch bolt{boltMesh()};
        void upload(const ShapeLists& shapes);
        void draw(int roundedLocation, bool detailed) const;
    };
    void resize(int width, int height);
    void makeShadowTargets();
    void freeTargets();
    void loadNoise();
    void loadWords();
    void updateGlowMap(const Scene& scene);
    void updateShadows(const Matrix& sunView);

    Quality quality_ = Quality::Medium;
    bool targetsStale_ = true;
    int outputWidth_ = 0;
    int outputHeight_ = 0;
    int builtWidth_ = 0;  // the output size that the targets were made for
    int builtHeight_ = 0;
    int steadyFrames_ = 0;

    Shader sceneShader_;
    Shader shadowShader_;
    Shader occlusionShader_;
    Shader blurShader_;
    Shader finalShader_;
    Shader smoothShader_;

    Batches fixed_;
    Batches stock_;
    Batches moving_;
    Batches walls_;

    Target stillShadow_;  // of everything that stands still, only drawn again when that changes
    Target shadow_;
    bool stillShadowStale_ = true;
    Vector3 shadowSun_{};
    Target scene_;
    Target occlusion_[2];
    Target glowNear_[2];
    Target glowWide_[2];
    Target final_;
    unsigned int noise_ = 0;
    Texture2D words_{};
    float lengthOfWords_ = 1;
    unsigned int glowMap_ = 0;
    std::vector<unsigned char> glowPixels_;

    Matrix viewProjection_{};
    Matrix inverse_{};
    Vector3 eye_{};
};

}  // namespace ff::view3d
