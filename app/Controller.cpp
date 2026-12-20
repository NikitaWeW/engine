#include "Camera.hpp"
#include "engine/io/Logging.hpp"
#include "engine/io/Window.hpp"
#include "engine/scene/Scene.hpp"
#include "GLFW/glfw3.h"

egn::Entity ControlledCamera::create(egn::RestrictedEntity<egn::Window> window, glm::vec3 pos, glm::vec3 target) {
    auto e = window.reg().create();
    auto up = glm::abs(glm::dot(glm::normalize(target - pos), glm::vec3{ 0, 1, 0 })) > 0.99 ? glm::vec3{ 1, 0, 0 } : glm::vec3{ 0, 1, 0 };
    auto q = glm::quat_cast(glm::lookAt(pos, target, up));
    e.emplace<ControlledCamera>() = {
        .window = window,
    };
    e.emplace<PositionedCamera>() = {
        .position = pos,
        // .pitchYaw = glm::vec2(glm::degrees(glm::pitch(q)), glm::degrees(glm::yaw(q)))
        .orientation = q,
    };
    e.emplace<egn::Camera3D>();
    e.emplace<egn::WindowEventListener>() = {
        .window = window
    };
    return e;
}

void ControlledCamera::update(egn::Registry &reg, float dt) {
    for(egn::Entity eCamera : reg.view<ControlledCamera, egn::WindowEventListener>()) {
        auto &engineCamera = eCamera.get<egn::Camera3D>();
        auto &cameraPosition = eCamera.get<PositionedCamera>();
        auto &camera = eCamera.get<ControlledCamera>();
        auto &listener = eCamera.get<egn::WindowEventListener>();
        auto &window = camera.window.get<egn::Window>();

        auto invView = glm::mat3(glm::inverse(engineCamera.viewMat));
        glm::vec3 right = invView * glm::vec3{ 1, 0, 0 };
        glm::vec3 up = invView * glm::vec3{ 0, 1, 0 };
        glm::vec3 forward = invView * glm::vec3{ 0, 0, -1 };

        ////////////////////////////////////////////////////////////////////////////////////////////////////

        glm::vec3 velocity{ 0, 0, 0 };
        glm::vec2 rotVel{0, 0};
        if(camera.locked) {
            if(glfwGetKey(window.handle, GLFW_KEY_W) == GLFW_PRESS)
                velocity += forward;
            if(glfwGetKey(window.handle, GLFW_KEY_S) == GLFW_PRESS)
                velocity -= forward;
            if(glfwGetKey(window.handle, GLFW_KEY_D) == GLFW_PRESS)
                velocity += right;
            if(glfwGetKey(window.handle, GLFW_KEY_A) == GLFW_PRESS)
                velocity -= right;
            if(glfwGetKey(window.handle, GLFW_KEY_E) == GLFW_PRESS)
                velocity += up;
            if(glfwGetKey(window.handle, GLFW_KEY_Q) == GLFW_PRESS)
                velocity -= up;


            if(glfwGetKey(window.handle, GLFW_KEY_UP) == GLFW_PRESS || glfwGetKey(window.handle, GLFW_KEY_K) == GLFW_PRESS) 
                rotVel -= glm::vec2{ 0, 1 } * camera.sensitivity * 50.0f;
            if(glfwGetKey(window.handle, GLFW_KEY_DOWN) == GLFW_PRESS || glfwGetKey(window.handle, GLFW_KEY_J) == GLFW_PRESS)
                rotVel += glm::vec2{ 0, 1 } * camera.sensitivity * 50.0f;
            if(glfwGetKey(window.handle, GLFW_KEY_RIGHT) == GLFW_PRESS || glfwGetKey(window.handle, GLFW_KEY_L) == GLFW_PRESS)
                rotVel += glm::vec2{ 1, 0 } * camera.sensitivity * 50.0f;
            if(glfwGetKey(window.handle, GLFW_KEY_LEFT) == GLFW_PRESS || glfwGetKey(window.handle, GLFW_KEY_H) == GLFW_PRESS)
                rotVel -= glm::vec2{ 1, 0 } * camera.sensitivity * 50.0f;
        }
        if(velocity != glm::vec3{ 0 })
            velocity = { glm::normalize(velocity) };
        velocity *= camera.speed * (glfwGetKey(window.handle, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ? camera.boost : 1);
        cameraPosition.position += velocity * dt;

        camera.rotation.velocity += rotVel;
        camera.rotation.falloff = rotVel == glm::vec2(0) ? glm::vec2(10) : glm::vec2(1);
        camera.rotation.edges = glm::vec2(0, 25);
        camera.rotation.update(dt);

        for(; !listener.keyEvents.empty(); listener.keyEvents.pop()) {
            auto const &event = listener.keyEvents.front();
            if(event.key == GLFW_KEY_ESCAPE && event.action == GLFW_PRESS) {
                camera.locked = !camera.locked;
                camera.firstTimeMovingMouse = true;
            }
        }
        glfwSetInputMode(window.handle, GLFW_CURSOR, camera.locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

        for(; !listener.cursorPosEvents.empty(); listener.cursorPosEvents.pop()) {
            auto const &event = listener.cursorPosEvents.front();
            
            if(!camera.firstTimeMovingMouse && camera.locked) {
                camera.rotation.value += glm::vec2(event.delta) * camera.sensitivity;
                camera.rotation.velocity = glm::vec2(0);
            }
            camera.firstTimeMovingMouse = false;
        }
        

        if(glm::abs(camera.rotation.value.y) > 90.0f) {
            camera.rotation.value.y = glm::clamp(camera.rotation.value.y, -90.0f, 90.0f);
            camera.rotation.velocity.y = 0.0f;
        }
        cameraPosition.orientation = glm::normalize(glm::angleAxis(glm::radians(camera.rotation.value.y), glm::vec3{ 1, 0, 0 }) *
                                            glm::angleAxis(glm::radians(camera.rotation.value.x), glm::vec3{ 0, 1, 0 }));

        for(; !listener.scrollEvents.empty(); listener.scrollEvents.pop()) {
            auto const &event = listener.scrollEvents.front();

            if(camera.locked) {
                cameraPosition.fov -= event.offset.y * 4;
                cameraPosition.fov = glm::clamp<float>(cameraPosition.fov, 0.2, 90);
            }
        }

        cameraPosition.ratio = (float) window.size.x / (float) window.size.y;

        engineCamera.viewport.extent = glm::max(glm::ivec2(0), static_cast<glm::ivec2>(window.size) - 2 * static_cast<glm::ivec2>(engineCamera.viewport.offset));
        engineCamera.scissor.extent = glm::max(glm::ivec2(0), static_cast<glm::ivec2>(window.size) - 2 * static_cast<glm::ivec2>(engineCamera.scissor.offset));

        ////////////////////////////////////////////////////////////////////////////////////////////////////
        // camera.viewMat =
        //     glm::rotate(glm::mat4{1.0f}, glm::radians(camera.pitchYaw.x), {1,0,0}) *
        //     glm::rotate(glm::mat4{1.0f}, glm::radians(camera.pitchYaw.y), {0,1,0}) *
        //     glm::translate(glm::mat4(1.0f), -camera.position);

        // LOG_VAR(camera.position);
        // LOG_VAR(velocity);
        // LOG_VAR(glm::mat4_cast(glm::normalize(cameraPosition.orientation)));
        // LOG_VAR(camera.viewMat);
    }
}

void PositionedCamera::update(egn::Registry &reg) {
    for(auto e : reg.view<PositionedCamera, egn::Camera3D>()) {
        auto &camera = e.get<egn::Camera3D>();
        auto &pos = e.get<PositionedCamera>();

        camera.projMat = glm::perspective<float>(glm::radians(pos.fov), pos.ratio, pos.znear, pos.zfar);
        camera.viewMat = glm::mat4_cast(glm::normalize(pos.orientation)) * glm::translate(glm::mat4(1.0f), -pos.position);
        camera.projMat[1][1] *= -1;
    }
}

