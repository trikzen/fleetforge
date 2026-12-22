#pragma once

#include "engine/agent.hpp"
#include "engine/order.hpp"
#include "raylib.h"

namespace ff {

// What each status looks like. Shared by every renderer, so blue, red, orange and yellow
// mean the same in every theme.

inline Color robotColour(const Agent& agent) {
    if (agent.state == AgentState::Broken) {
        return Color{60, 60, 66, 255};  // dark grey: switched off
    }
    return agent.blocked ? RED : agent.isCarrying() ? DARKBLUE : BLUE;
}

// A shelf with an order nobody has taken yet is orange (and flashes), one with a robot on
// its way is yellow.
inline Color orderColour(OrderStatus status) {
    return status == OrderStatus::Waiting ? ORANGE : GOLD;
}

constexpr Color kCargoColour = YELLOW;     // the box on a robot that carries an order
constexpr Color kBrokenMarkColour = RED;   // the cross on a broken robot

// The battery bar on a robot.
constexpr Color kBatteryLow = RED;
constexpr Color kBatteryOk = LIME;  // also while charging
constexpr Color kBatteryCase = Color{20, 20, 24, 255};  // the empty part, and its outline

constexpr Color kChargerBolt = YELLOW;     // the lightning bolt on a charging station

}  // namespace ff
