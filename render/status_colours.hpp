#pragma once

#include "engine/agent.hpp"
#include "engine/order.hpp"
#include "raylib.h"

namespace ff {

// What each status looks like. Shared by every renderer, so blue, red, orange and yellow
// mean the same in every theme.

constexpr Color kRobotColour = {22, 119, 240, 255};    // blue, also while carrying
constexpr Color kBlockedColour = {229, 57, 53, 255};   // red: waiting for others to pass
constexpr Color kBrokenColour = {128, 132, 140, 255};  // grey: switched off

inline Color robotColour(const Agent& agent) {
    if (agent.state == AgentState::Broken) {
        return kBrokenColour;
    }
    return agent.blocked ? kBlockedColour : kRobotColour;
}

// A shelf with an order nobody has taken yet is orange (and flashes), one with a robot on
// its way is yellow.
inline Color orderColour(OrderStatus status) {
    return status == OrderStatus::Waiting ? ORANGE : GOLD;
}

constexpr Color kCargoColour = YELLOW;     // the box on a robot that carries an order
constexpr Color kBrokenMarkColour = WHITE;  // the cross on a broken robot

// The battery bar on a robot.
constexpr Color kBatteryLow = RED;
constexpr Color kBatteryOk = LIME;  // also while charging
constexpr Color kBatteryCase = Color{20, 20, 24, 255};  // the empty part, and its outline

constexpr Color kChargerBolt = YELLOW;     // the lightning bolt on a charging station

// No access zones: hazard tape, the same in every theme.
constexpr Color kNoAccessBase = {58, 52, 46, 255};
constexpr Color kNoAccessStripe = {226, 148, 38, 255};

}  // namespace ff
