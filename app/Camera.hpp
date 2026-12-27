#pragma once
#include "VelocityVariable.hpp"
#include "glm/gtc/quaternion.hpp"
#include "engine/core/ECS.hpp"
#include "engine/io/Window.hpp"

struct PositionedCamera {
    glm::vec3 position;
    glm::quat orientation;

    float fov = 90.0f;
    float ratio = 1.0f;
    float znear = 0.01f;
    float zfar = 1000.0f;

    static void update(egn::Registry &reg);
};

struct ControlledCamera {
    egn::Entity window;

    float speed = 5;
    float boost = 20;
    float sensitivity = 0.1;
    bool firstTimeMovingMouse = true;
    bool locked = true;
    VelocityVariable<glm::vec2> rotation;

    static egn::Entity create(egn::RestrictedEntity<egn::Window> window, glm::vec3 pos = { 0, 0, 0 }, glm::vec3 target = { 0, 0, -10 });
    static void update(egn::Registry &reg, float dt);
};

