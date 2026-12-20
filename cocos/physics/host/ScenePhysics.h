#pragma once

#include "physics/PhysicsSDK.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace cc {
class Node;
class Scene;
}

namespace cc::physics::host {

class CC_DLL ScenePhysics final {
public:
    using Id = uint64_t;
    enum class Kind { Body, Shape, Joint, Controller };

    struct NativeObject {
        std::unique_ptr<ILifecycle> object;
        uint32_t nativeId{0};
    };

    struct Lifetime {
        ScenePhysics *context;
    };

    struct Event {
        enum class Type { Contact, Trigger, ControllerContact, ControllerTrigger };
        Type type;
        ETouchState state;
        Id first;
        Id second;
        std::vector<ContactPoint> contacts;
        std::vector<CharacterControllerContact> controllerContacts;
    };

    using Initialize = std::function<NativeObject(ScenePhysics &, World &, Node &)>;
    using Configure = std::function<void(ILifecycle &)>;
    using EventCallback = std::function<void(const Event &)>;

    explicit ScenePhysics(Scene &scene);
    ~ScenePhysics();
    ScenePhysics(const ScenePhysics &) = delete;
    ScenePhysics &operator=(const ScenePhysics &) = delete;

    std::weak_ptr<Lifetime> lifetime() const;
    uint64_t generation() const;
    World *world() const;

    // An initializer creates and initializes the wrapper. The scene runs its enable,
    // disable and destroy hooks and may recreate the wrapper on scene reentry.
    Id addObject(Node &node, Kind kind, uint32_t typeTag, Initialize initialize);
    bool removeObject(Id id, uint64_t generation);
    bool hasObject(Id id, uint64_t generation) const;
    ILifecycle *object(Id id, uint64_t generation) const;
    uint32_t typeTag(Id id, uint64_t generation) const;
    Id findObject(const Node &node, Kind kind, size_t index = 0) const;
    Id findNativeObject(uint32_t nativeId) const;
    bool configure(Id id, uint64_t generation, uint32_t key, Configure configure);
    bool setJointTarget(Id joint, uint64_t generation, Id body);
    void setEventCallback(EventCallback callback);

    bool activate();
    void deactivate();
    void resetTime();
    void step(float dt, bool paused);
    void onHierarchyChanged();
    void onNodeDestroyed(Node &node);
    static void onSubtreeAttached(Node &root, Scene &destination);

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace cc::physics::host
