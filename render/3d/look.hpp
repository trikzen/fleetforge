#pragma once

#include <array>

#include "engine/config.hpp"
#include "raylib.h"

namespace ff::view3d {

// Everything that differs between the day and the night shift: colours, light and glow. The shapes
// are the same.
struct Look {
    // Things
    Color floor;
    Color wall;
    Color door;
    Color window;
    float windowGlow;
    Color rackPost;
    Color rackBeam;
    Color rackShelf;
    std::array<Color, 4> cartons;
    Color cargo;
    Color robotBody;
    Color zone;      // the floor where parcels are dropped off
    Color zoneMark;  // the line round it and the words on it
    Color paint;     // yellow floor lines and door posts
    Color bay;       // charging station
    Color ceiling;
    // Statuses: the same meaning as in 2D
    Color orderWaiting;
    Color orderTaken;
    Color route;
    float statusGlow;  // how bright lights, routes and pins are
    float orderGlow;   // how bright the boxes of an order are; 0 = just coloured
    // Light
    Vector3 sunDirection;
    Vector3 sun;
    Vector3 sky;
    Vector3 ground;
    Vector3 fog;
    float fogDensity;
    bool headlights;
    float glowPower;  // coloured light on the floor
    // Finishing
    Vector3 backdropTop;
    Vector3 backdropBottom;
    float exposure;
    float glow;
    float vignette;
};

const Look& lookOf(Shift shift);

}  // namespace ff::view3d
