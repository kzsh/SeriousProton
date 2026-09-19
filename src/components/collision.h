#pragma once

#include <algorithm>
#include <cmath>
#include <glm/vec2.hpp>


class b2Body;
namespace sp {
namespace multiplayer { class TransformReplication; class PhysicsReplication; }
class CollisionSystem;

// Transform component, to give an entity a position and rotation in the 3D world.
class Transform
{
public:
    glm::vec2 getPosition() const { return position; }
    float getRotation() const { return rotation; }

    void setPosition(glm::vec2 v) { position = v; position_user_set = true; multiplayer_dirty = true; }
    void setRotation(float angle) { rotation = angle; rotation_user_set = true; multiplayer_dirty = true; }
    // Only use the NoReplication version if the client simulates the same movement.
    void setPositionNoReplication(glm::vec2 v) { position = v; position_user_set = true; }
    void setRotationNoReplication(float angle) { rotation = angle; rotation_user_set = true; }
private:
    bool position_user_set = false;
    bool rotation_user_set = false;
    bool multiplayer_dirty = false;

    glm::vec2 position{};
    float rotation = 0.0f;

    float last_send_time = 0.0f;
    glm::vec2 last_send_position{};
    float last_send_rotation = 0.0f;

    friend class sp::CollisionSystem;
    friend class sp::multiplayer::TransformReplication;
};

// The physics component will give the entity a physical presents in the physic simulation
//  this includes collision feedback. A physics component does nothing on it's own, it needs a Position component as well.
//  The position component will be updated by the physics system on each physics step. Updating the position component from another location will force the
//  physics to move the object to that position.
class Physics
{
public:
    enum class Type {
        Sensor,
        Dynamic,
        Static,
    };
    enum class Shape {
        Circle,
        Rectangle,
    };
    Type getType() const { return type; }
    void setType(Type type) { if (type == this->type) return; this->type = type; physics_dirty = true; multiplayer_dirty = true; }
    void setCircle(Type type, float radius) { if (type == this->type && shape == Shape::Circle && size.x == radius) return; this->type = type; shape = Shape::Circle; size.x = radius; size.y = radius; physics_dirty = true; multiplayer_dirty = true; }
    void setRectangle(Type type, glm::vec2 new_size) { if (type == this->type && shape == Shape::Rectangle && size == new_size) return; this->type = type; shape = Shape::Rectangle; size = new_size; physics_dirty = true; multiplayer_dirty = true; }
    Shape getShape() const { return shape; }
    glm::vec2 getSize() const { return size; }
    // Bounding radius: for circles returns the radius, for rectangles returns the longer half-extent.
    float getRadius() const { return shape == Shape::Rectangle ? std::max(size.x, size.y) : size.x; }

    // Distance from center to edge along a world-space direction, given the object's rotation.
    // For circles, direction and rotation are ignored. For rectangles, this finds where
    // a ray from center hits the rotated rectangle's edge.
    //
    //       size.y
    //     +--------+
    //     |        |  A ray from center toward the incoming hit direction
    //     |   o----+---> hits the near edge, not the far corner.
    //     |        |  size.x
    //     +--------+
    //
    float getEdgeDistance(glm::vec2 world_direction, float object_rotation_deg) const {
        if (shape == Shape::Circle) return size.x;
        // Rotate world direction into the rectangle's local frame.
        float rad = object_rotation_deg * (float(M_PI) / 180.0f);
        float cos_r = std::cos(rad);
        float sin_r = std::sin(rad);
        // local = inverse-rotate(world_direction)
        float lx = std::abs(world_direction.x * cos_r + world_direction.y * sin_r);
        float ly = std::abs(-world_direction.x * sin_r + world_direction.y * cos_r);
        // Avoid division by zero on axis-aligned hits.
        if (lx < 1e-6f) return size.y;
        if (ly < 1e-6f) return size.x;
        // Ray from origin in direction (lx, ly) hits the AABB with half-extents (size.x, size.y)
        // at t = min(size.x/lx, size.y/ly). Scale by direction length to get world distance.
        float len = std::sqrt(lx * lx + ly * ly);
        return std::min(size.x / lx, size.y / ly) * len;
    }

    glm::vec2 getVelocity() const { return linear_velocity; }
    float getAngularVelocity() const { return angular_velocity; }

    void setVelocity(glm::vec2 velocity) { linear_velocity_user_set = true; linear_velocity = velocity; }
    void setAngularVelocity(float velocity) { angular_velocity_user_set = true; angular_velocity = velocity; }
private:
    bool physics_dirty = true;
    bool multiplayer_dirty = false;

    Type type = Type::Sensor;
    Shape shape = Shape::Circle;
    glm::vec2 size{1.0, 1.0};

    b2Body* body = nullptr;
    glm::vec2 linear_velocity{};
    float angular_velocity = 0.0f;
    bool linear_velocity_user_set = false;
    bool angular_velocity_user_set = false;

    friend class sp::CollisionSystem;
    friend class sp::multiplayer::PhysicsReplication;
};

}