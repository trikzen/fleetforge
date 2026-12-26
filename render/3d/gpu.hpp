#pragma once

#include <string>
#include <vector>

#include "raylib.h"

namespace ff::view3d {

// How a surface is painted. The numbers match
// `material` in assets/shaders/scene.fs.
enum class Material { Plain = 0, Concrete = 1, Cardboard = 2, Panels = 3,
                      Paint = 4, NoAccess = 5, Words = 6 };  // on the floor, from Paint on

// One thing to draw: a shape that is turned, moved, sized and coloured. The graphics card gets
// a list of these and draws them all in one go ("instancing").
struct Instance {
    float row0[4];  // the first three rows of a matrix: turn and move
    float row1[4];
    float row2[4];
    float size[4];     // width, height, depth, and how round the edges of a box are
    float colour[4];   // red, green, blue, and how much it glows (0 = not at all)
    float surface[4];  // material, roughness, and for words how wide and high they are
};

struct Mesh3D {
    std::vector<float> vertices;  // 6 floats each: position, normal
    bool rounded = false;         // a box whose edges can be rounded
};
Mesh3D boxMesh();       // 54 triangles
Mesh3D plainBoxMesh();  // 12 triangles, for boxes without rounded edges
Mesh3D cylinderMesh(int sides);
Mesh3D sphereMesh();
Mesh3D coneMesh(int sides);
Mesh3D boltMesh();  // a lightning bolt, standing up

// A shape on the graphics card with a list of instances of it. It can have a simple version of the
// shape too, for far away and for shadows.
class Batch {
public:
    explicit Batch(const Mesh3D& mesh, const Mesh3D* simple = nullptr);
    ~Batch();
    Batch(const Batch&) = delete;
    Batch& operator=(const Batch&) = delete;

    void upload(const std::vector<Instance>& instances);
    void draw(int roundedLocation, bool detailed) const;

private:
    struct Shape {
        unsigned int vao = 0;
        unsigned int buffer = 0;
        int vertices = 0;
    };
    static Shape loadShape(const Mesh3D& mesh);
    void attachInstances();

    std::vector<Shape> shapes_;  // detailed, and maybe simple
    unsigned int instanceBuffer_ = 0;
    int count_ = 0;
    int capacity_ = 0;
    bool rounded_ = false;
};

// A picture we can draw into, and read back in a later pass.
struct Target {
    unsigned int framebuffer = 0;
    unsigned int colour = 0;  // texture ids, 0 = none
    unsigned int depth = 0;
    int width = 0;
    int height = 0;
};
enum class ColourFormat { None, Rgba8, Rgba16f };
Target makeTarget(int width, int height, ColourFormat colour, bool depth);
void freeTarget(Target& target);

// Loads two files from assets/shaders/ and adds the version line this platform needs.
Shader loadShaderPair(const std::string& vertexFile, const std::string& fragmentFile);

void setInt(const Shader& shader, const char* name, int value);
void setFloat(const Shader& shader, const char* name, float value);
void setVec2(const Shader& shader, const char* name, float x, float y);
void setVec3(const Shader& shader, const char* name, Vector3 value);
void setMatrix(const Shader& shader, const char* name, const Matrix& value);
void setTexture(const Shader& shader, const char* name, int slot, unsigned int texture);

// Copies the depth of one target into another of the same size.
void copyDepth(const Target& from, const Target& to);

// Runs a shader over a whole target, or over the part of the window that starts at x and y pixels
// from its bottom left.
void fullPass(const Shader& shader, const Target& target, int x = 0, int y = 0);

}  // namespace ff::view3d
