#include "render/3d/gpu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "raymath.h"
#include "rlgl.h"

namespace ff::view3d {

namespace {

void addVertex(Mesh3D& mesh, Vector3 position, Vector3 normal) {
    mesh.vertices.insert(mesh.vertices.end(),
                         {position.x, position.y, position.z, normal.x, normal.y, normal.z});
}

// Turns every triangle so that it is seen counter-clockwise from outside. Then the graphics card
// can skip the ones that face away.
Mesh3D facingOut(Mesh3D mesh) {
    std::vector<float>& v = mesh.vertices;
    const auto vector = [&](std::size_t i) { return Vector3{v[i], v[i + 1], v[i + 2]}; };
    // Pushed out along the normal, because the borders of a rounded box have no size before that.
    const auto point = [&](std::size_t i) {
        return Vector3Add(vector(i), Vector3Scale(vector(i + 3), 0.1f));
    };
    for (std::size_t i = 0; i + 18 <= v.size(); i += 18) {
        const Vector3 faces = Vector3CrossProduct(Vector3Subtract(point(i + 6), point(i)),
                                                  Vector3Subtract(point(i + 12), point(i)));
        const Vector3 out =
            Vector3Add(vector(i + 3), Vector3Add(vector(i + 9), vector(i + 15)));
        if (Vector3DotProduct(faces, out) < 0) {
            std::swap_ranges(v.begin() + static_cast<std::ptrdiff_t>(i + 6),
                             v.begin() + static_cast<std::ptrdiff_t>(i + 12),
                             v.begin() + static_cast<std::ptrdiff_t>(i + 12));
        }
    }
    return mesh;
}

}  // namespace

// Every face is a flat middle with a thin border that leans towards the neighbouring faces. All
// points sit exactly on the corners of the box; the vertex shader pushes them out along their
// normal, by the wanted roundness. With roundness 0 the borders vanish and the box is sharp.
Mesh3D boxMesh() {
    Mesh3D mesh;
    mesh.rounded = true;
    for (int axis = 0; axis < 3; ++axis) {
        for (int side = -1; side <= 1; side += 2) {
            const auto vertex = [&](int i, int j) {
                const int a = (axis + 1) % 3;
                const int b = (axis + 2) % 3;
                float position[3];
                float normal[3];
                position[axis] = 0.5f * side;
                position[a] = i < 2 ? -0.5f : 0.5f;
                position[b] = j < 2 ? -0.5f : 0.5f;
                normal[axis] = static_cast<float>(side);
                normal[a] = i == 0 ? -1.0f : (i == 3 ? 1.0f : 0.0f);
                normal[b] = j == 0 ? -1.0f : (j == 3 ? 1.0f : 0.0f);
                addVertex(mesh, {position[0], position[1], position[2]},
                          Vector3Normalize({normal[0], normal[1], normal[2]}));
            };
            for (int i = 0; i < 3; ++i) {
                for (int j = 0; j < 3; ++j) {
                    vertex(i, j);
                    vertex(i + 1, j);
                    vertex(i + 1, j + 1);
                    vertex(i, j);
                    vertex(i + 1, j + 1);
                    vertex(i, j + 1);
                }
            }
        }
    }
    return facingOut(std::move(mesh));
}

Mesh3D plainBoxMesh() {
    Mesh3D mesh;
    for (int axis = 0; axis < 3; ++axis) {
        for (int side = -1; side <= 1; side += 2) {
            const auto vertex = [&](float i, float j) {
                float position[3];
                float normal[3] = {0, 0, 0};
                position[axis] = 0.5f * side;
                position[(axis + 1) % 3] = i;
                position[(axis + 2) % 3] = j;
                normal[axis] = static_cast<float>(side);
                addVertex(mesh, {position[0], position[1], position[2]},
                          {normal[0], normal[1], normal[2]});
            };
            vertex(-0.5f, -0.5f);
            vertex(0.5f, -0.5f);
            vertex(0.5f, 0.5f);
            vertex(-0.5f, -0.5f);
            vertex(0.5f, 0.5f);
            vertex(-0.5f, 0.5f);
        }
    }
    return facingOut(std::move(mesh));
}

Mesh3D cylinderMesh(int sides) {
    Mesh3D mesh;
    for (int i = 0; i < sides; ++i) {
        const float a = 2 * PI * i / sides;
        const float b = 2 * PI * (i + 1) / sides;
        const Vector3 na{std::cos(a), 0, std::sin(a)};
        const Vector3 nb{std::cos(b), 0, std::sin(b)};
        const auto at = [](Vector3 n, float y) { return Vector3{n.x * 0.5f, y, n.z * 0.5f}; };
        addVertex(mesh, at(na, -0.5f), na);
        addVertex(mesh, at(nb, -0.5f), nb);
        addVertex(mesh, at(nb, 0.5f), nb);
        addVertex(mesh, at(na, -0.5f), na);
        addVertex(mesh, at(nb, 0.5f), nb);
        addVertex(mesh, at(na, 0.5f), na);
        for (const float y : {-0.5f, 0.5f}) {
            const Vector3 up{0, y * 2, 0};
            addVertex(mesh, {0, y, 0}, up);
            addVertex(mesh, at(na, y), up);
            addVertex(mesh, at(nb, y), up);
        }
    }
    return facingOut(std::move(mesh));
}

Mesh3D sphereMesh() {
    constexpr int kRings = 10;
    constexpr int kSides = 16;
    Mesh3D mesh;
    const auto vertex = [&](int ring, int side) {
        const float up = PI * ring / kRings;
        const float round = 2 * PI * side / kSides;
        const Vector3 n{std::sin(up) * std::cos(round), std::cos(up),
                        std::sin(up) * std::sin(round)};
        addVertex(mesh, Vector3Scale(n, 0.5f), n);
    };
    for (int ring = 0; ring < kRings; ++ring) {
        for (int side = 0; side < kSides; ++side) {
            vertex(ring, side);
            vertex(ring + 1, side);
            vertex(ring + 1, side + 1);
            vertex(ring, side);
            vertex(ring + 1, side + 1);
            vertex(ring, side + 1);
        }
    }
    return facingOut(std::move(mesh));
}

// Tip at the bottom, for the pins above shelves.
Mesh3D coneMesh(int sides) {
    Mesh3D mesh;
    for (int i = 0; i < sides; ++i) {
        const float a = 2 * PI * i / sides;
        const float b = 2 * PI * (i + 1) / sides;
        const Vector3 na = Vector3Normalize({std::cos(a), -0.5f, std::sin(a)});
        const Vector3 nb = Vector3Normalize({std::cos(b), -0.5f, std::sin(b)});
        addVertex(mesh, {0, -0.5f, 0}, Vector3Normalize(Vector3Add(na, nb)));
        addVertex(mesh, {std::cos(a) * 0.5f, 0.5f, std::sin(a) * 0.5f}, na);
        addVertex(mesh, {std::cos(b) * 0.5f, 0.5f, std::sin(b) * 0.5f}, nb);
    }
    return facingOut(std::move(mesh));
}

// The outline goes round counter-clockwise. The front and the back are a bit smaller than the middle,
// so there is a slanted edge that catches the light.
Mesh3D boltMesh() {
    constexpr std::size_t kCorners = 6;
    constexpr std::array<Vector2, kCorners> kOutline = {{{0.14f, 0.5f}, {-0.44f, -0.09f},
                                                         {-0.05f, -0.09f}, {-0.14f, -0.5f},
                                                         {0.44f, 0.12f}, {0.06f, 0.12f}}};
    // Which corners make the triangles of the front and the back.
    constexpr std::array<std::array<std::size_t, 3>, 4> kTriangles = {
        {{0, 1, 2}, {0, 2, 5}, {2, 3, 4}, {2, 4, 5}}};
    constexpr float kSlantFrom = 0.28f;  // depth where the slanted edge starts; 0.5 is the front
    constexpr float kSlantWidth = 0.035f;
    constexpr float kLongestMove = 0.1f;  // sharp corners would move too far in

    std::array<Vector2, kCorners> outward;  // of the side from this corner to the next
    for (std::size_t i = 0; i < kCorners; ++i) {
        const Vector2 side = Vector2Subtract(kOutline[(i + 1) % kCorners], kOutline[i]);
        outward[i] = Vector2Normalize({side.y, -side.x});
    }
    std::array<Vector2, kCorners> front;
    for (std::size_t i = 0; i < kCorners; ++i) {
        const Vector2 both = Vector2Add(outward[(i + kCorners - 1) % kCorners], outward[i]);
        const float move =
            std::min(kLongestMove, 2 * kSlantWidth / Vector2DotProduct(both, both));
        front[i] = Vector2Subtract(kOutline[i], Vector2Scale(both, move));
    }

    Mesh3D mesh;
    const auto quad = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 normal) {
        for (const Vector3& corner : {a, b, c, a, c, d}) {
            addVertex(mesh, corner, normal);
        }
    };
    for (std::size_t i = 0; i < kCorners; ++i) {
        const std::size_t next = (i + 1) % kCorners;
        const Vector2 a = kOutline[i];
        const Vector2 b = kOutline[next];
        quad({a.x, a.y, -kSlantFrom}, {b.x, b.y, -kSlantFrom}, {b.x, b.y, kSlantFrom},
             {a.x, a.y, kSlantFrom}, {outward[i].x, outward[i].y, 0});
        for (const float side : {-1.0f, 1.0f}) {
            quad({a.x, a.y, side * kSlantFrom}, {b.x, b.y, side * kSlantFrom},
                 {front[next].x, front[next].y, side * 0.5f}, {front[i].x, front[i].y, side * 0.5f},
                 Vector3Normalize({outward[i].x, outward[i].y, side}));
        }
    }
    for (const float side : {-1.0f, 1.0f}) {
        for (const auto& triangle : kTriangles) {
            for (const std::size_t i : triangle) {
                addVertex(mesh, {front[i].x, front[i].y, side * 0.5f}, {0, 0, side});
            }
        }
    }
    return facingOut(std::move(mesh));
}

Batch::Batch(const Mesh3D& mesh, const Mesh3D* simple) : rounded_(mesh.rounded) {
    shapes_.push_back(loadShape(mesh));
    if (simple != nullptr) {
        shapes_.push_back(loadShape(*simple));
    }
}

Batch::~Batch() {
    for (const Shape& shape : shapes_) {
        rlUnloadVertexArray(shape.vao);
        rlUnloadVertexBuffer(shape.buffer);
    }
    if (instanceBuffer_ != 0) {
        rlUnloadVertexBuffer(instanceBuffer_);
    }
}

Batch::Shape Batch::loadShape(const Mesh3D& mesh) {
    constexpr int kStride = 6 * sizeof(float);
    Shape shape;
    shape.vertices = static_cast<int>(mesh.vertices.size() / 6);
    shape.vao = rlLoadVertexArray();
    rlEnableVertexArray(shape.vao);
    shape.buffer = rlLoadVertexBuffer(
        mesh.vertices.data(), static_cast<int>(mesh.vertices.size() * sizeof(float)), false);
    rlSetVertexAttribute(0, 3, RL_FLOAT, false, kStride, 0);
    rlEnableVertexAttribute(0);
    rlSetVertexAttribute(1, 3, RL_FLOAT, false, kStride, 3 * sizeof(float));
    rlEnableVertexAttribute(1);
    rlDisableVertexArray();
    return shape;
}

void Batch::attachInstances() {
    // Attributes 2 to 7 step forward once per instance instead of once per vertex.
    for (const Shape& shape : shapes_) {
        rlEnableVertexArray(shape.vao);
        rlEnableVertexBuffer(instanceBuffer_);
        for (int i = 0; i < 6; ++i) {
            const auto index = static_cast<unsigned int>(2 + i);
            rlSetVertexAttribute(index, 4, RL_FLOAT, false, sizeof(Instance),
                                 i * 4 * static_cast<int>(sizeof(float)));
            rlEnableVertexAttribute(index);
            rlSetVertexAttributeDivisor(index, 1);
        }
    }
    rlDisableVertexArray();
}

void Batch::upload(const std::vector<Instance>& instances) {
    count_ = static_cast<int>(instances.size());
    if (count_ == 0) {
        return;
    }
    const int bytes = count_ * static_cast<int>(sizeof(Instance));
    if (count_ > capacity_) {
        // Too small: get a bigger one, with room to grow so this rarely happens.
        if (instanceBuffer_ != 0) {
            rlUnloadVertexBuffer(instanceBuffer_);
        }
        capacity_ = count_ + count_ / 2 + 16;
        instanceBuffer_ = rlLoadVertexBuffer(
            nullptr, capacity_ * static_cast<int>(sizeof(Instance)), true);
        attachInstances();
    }
    rlUpdateVertexBuffer(instanceBuffer_, instances.data(), bytes, 0);
}

void Batch::draw(int roundedLocation, bool detailed) const {
    if (count_ == 0) {
        return;
    }
    const Shape& shape = detailed ? shapes_.front() : shapes_.back();
    const float rounded = rounded_ && (detailed || shapes_.size() == 1) ? 1.0f : 0.0f;
    rlSetUniform(roundedLocation, &rounded, RL_SHADER_UNIFORM_FLOAT, 1);
    rlEnableVertexArray(shape.vao);
    rlDrawVertexArrayInstanced(0, shape.vertices, count_);
    rlDisableVertexArray();
}

Target makeTarget(int width, int height, ColourFormat colour, bool depth) {
    Target target;
    target.width = std::max(1, width);
    target.height = std::max(1, height);
    target.framebuffer = rlLoadFramebuffer();
    if (colour != ColourFormat::None) {
        const int format = colour == ColourFormat::Rgba16f
                               ? RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16
                               : RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        target.colour = rlLoadTexture(nullptr, target.width, target.height, format, 1);
        rlTextureParameters(target.colour, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR);
        rlTextureParameters(target.colour, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR);
        rlTextureParameters(target.colour, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP);
        rlTextureParameters(target.colour, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
        rlFramebufferAttach(target.framebuffer, target.colour, RL_ATTACHMENT_COLOR_CHANNEL0,
                            RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (depth) {
        target.depth = rlLoadTextureDepth(target.width, target.height, false);
        rlFramebufferAttach(target.framebuffer, target.depth, RL_ATTACHMENT_DEPTH,
                            RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (!rlFramebufferComplete(target.framebuffer)) {
        throw std::runtime_error("this graphics card can't draw into the pictures 3D needs");
    }
    return target;
}

void freeTarget(Target& target) {
    if (target.framebuffer == 0) {
        return;
    }
    // Textures first: rlUnloadFramebuffer looks up the attached depth and frees that itself.
    if (target.colour != 0) {
        rlUnloadTexture(target.colour);
    }
    rlUnloadFramebuffer(target.framebuffer);
    target = {};
}

Shader loadShaderPair(const std::string& vertexFile, const std::string& fragmentFile) {
#if defined(PLATFORM_WEB)
    const std::string version =
        "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
#else
    const std::string version = "#version 330\n";
#endif
    const auto read = [&](const std::string& file) {
        char* text = LoadFileText(("assets/shaders/" + file).c_str());
        if (text == nullptr) {
            throw std::runtime_error("can't read assets/shaders/" + file);
        }
        const std::string code = version + text;
        UnloadFileText(text);
        return code;
    };
    const Shader shader =
        LoadShaderFromMemory(read(vertexFile).c_str(), read(fragmentFile).c_str());
    if (shader.id == rlGetShaderIdDefault()) {
        throw std::runtime_error("shader " + fragmentFile + " doesn't compile, see the log");
    }
    return shader;
}

void setInt(const Shader& shader, const char* name, int value) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &value, SHADER_UNIFORM_INT);
}
void setFloat(const Shader& shader, const char* name, float value) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &value, SHADER_UNIFORM_FLOAT);
}
void setVec2(const Shader& shader, const char* name, float x, float y) {
    const float values[2] = {x, y};
    SetShaderValue(shader, GetShaderLocation(shader, name), values, SHADER_UNIFORM_VEC2);
}
void setVec3(const Shader& shader, const char* name, Vector3 value) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &value, SHADER_UNIFORM_VEC3);
}
void setMatrix(const Shader& shader, const char* name, const Matrix& value) {
    SetShaderValueMatrix(shader, GetShaderLocation(shader, name), value);
}
void setTexture(const Shader& shader, const char* name, int slot, unsigned int texture) {
    rlEnableShader(shader.id);
    rlActiveTextureSlot(slot);
    rlEnableTexture(texture);
    rlSetUniform(GetShaderLocation(shader, name), &slot, RL_SHADER_UNIFORM_INT, 1);
}

void copyDepth(const Target& from, const Target& to) {
    constexpr int kDepthBit = 0x00000100;  // GL_DEPTH_BUFFER_BIT
    rlBindFramebuffer(RL_READ_FRAMEBUFFER, from.framebuffer);
    rlBindFramebuffer(RL_DRAW_FRAMEBUFFER, to.framebuffer);
    rlBlitFramebuffer(0, 0, from.width, from.height, 0, 0, to.width, to.height, kDepthBit);
}

void fullPass(const Shader& shader, const Target& target, int x, int y) {
    rlEnableFramebuffer(target.framebuffer);
    rlViewport(x, y, target.width, target.height);
    rlEnableShader(shader.id);
    rlLoadDrawQuad();
}

}  // namespace ff::view3d
