#include "render/3d/look.hpp"

#include <cmath>

#include "raymath.h"

namespace ff::view3d {

namespace {

constexpr Color rgb(unsigned int hex) {
    return {static_cast<unsigned char>(hex >> 16), static_cast<unsigned char>(hex >> 8),
            static_cast<unsigned char>(hex), 255};
}

// Light adds up, screen colours don't, so light is kept in "linear" numbers.
Vector3 light(unsigned int hex, float power) {
    const Color c = rgb(hex);
    const auto linear = [&](unsigned char v) { return std::pow(v / 255.0f, 2.2f) * power; };
    return {linear(c.r), linear(c.g), linear(c.b)};
}

Look dayShift() {
    Look look{};
    look.floor = rgb(0xb9b7b0);
    look.wall = rgb(0xd9dad6);
    look.door = rgb(0x7f8b97);
    look.window = rgb(0xcfe9ff);
    look.windowGlow = 1.15f;
    look.rackPost = rgb(0x2f5d9b);
    look.rackBeam = rgb(0xe8762b);
    look.rackShelf = rgb(0xa8855a);
    look.cartons = {rgb(0xc39a68), rgb(0xb58a58), rgb(0xcfa878), rgb(0xd8cdb8)};
    look.cargo = rgb(0xb98d5c);
    look.robotBody = rgb(0xff8a00);
    look.zone = rgb(0x5f9f7e);
    look.zoneMark = rgb(0xf4f6f6);
    look.paint = rgb(0xf2c230);
    look.bay = rgb(0x2166d1);
    look.ceiling = rgb(0xc4c8cc);
    look.orderWaiting = rgb(0xff5a1f);
    look.orderTaken = rgb(0xffd21f);
    look.route = rgb(0x2f86ff);
    look.statusGlow = 1.4f;
    look.orderGlow = 0;
    look.sunDirection = Vector3Normalize({-0.55f, 1.15f, 0.42f});
    look.sun = light(0xfff0d8, 2.6f);
    look.sky = light(0xdfeaff, 0.75f);
    look.ground = light(0xb8aa98, 0.42f);
    look.fog = light(0xdfe6ee, 1);
    look.fogDensity = 0.004f;
    look.headlights = false;
    look.glowPower = 0;
    look.backdropTop = {0.80f, 0.86f, 0.92f};
    look.backdropBottom = {0.62f, 0.66f, 0.70f};
    look.exposure = 0.56f;
    look.glow = 0.12f;
    look.vignette = 0.5f;
    return look;
}

Look nightShift() {
    Look look = dayShift();
    look.floor = rgb(0x74777f);
    look.wall = rgb(0x6a6f7a);
    look.door = rgb(0x4b525e);
    look.window = rgb(0x25406b);
    look.windowGlow = 0.5f;
    look.rackPost = rgb(0x39424f);
    look.rackBeam = rgb(0x8a5a35);
    look.cartons = {rgb(0x9a7a55), rgb(0x8c6c48), rgb(0xa58a68), rgb(0x7f6242)};
    look.zone = rgb(0x3f7a60);
    look.zoneMark = rgb(0xb8dccb);
    look.ceiling = rgb(0x3a404c);
    look.route = rgb(0x2f9bff);
    look.statusGlow = 3.0f;
    look.orderGlow = 1.15f;
    look.sunDirection = Vector3Normalize({0.6f, 1.3f, 0.5f});
    look.sun = light(0x8fa8ff, 0.34f);
    look.sky = light(0x6a82c0, 0.22f);
    look.ground = light(0x3a4358, 0.12f);
    look.fog = light(0x0a0e18, 1);
    look.fogDensity = 0.012f;
    look.headlights = true;
    look.glowPower = 2.6f;
    look.backdropTop = {0.03f, 0.045f, 0.08f};
    look.backdropBottom = {0.05f, 0.06f, 0.09f};
    look.exposure = 1.15f;
    look.glow = 0.5f;
    look.vignette = 0.9f;
    return look;
}

}  // namespace

const Look& lookOf(Shift shift) {
    static const Look day = dayShift();
    static const Look night = nightShift();
    return shift == Shift::Night ? night : day;
}

}  // namespace ff::view3d
