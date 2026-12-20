#include "physics/host/ScenePhysics.h"

#include "2d/Node.h"
#include "2d/Scene.h"
#include "base/Director.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <map>
#include <unordered_map>
#include <utility>

namespace cc::physics::host {
namespace {

using Kind = ScenePhysics::Kind;
using Id = ScenePhysics::Id;
using Event = ScenePhysics::Event;

constexpr std::array buildOrder{Kind::Body, Kind::Shape, Kind::Controller, Kind::Joint};
constexpr std::array releaseOrder{Kind::Joint, Kind::Controller, Kind::Shape, Kind::Body};

const Scene *sceneForNode(const Node &node) {
    if (const auto *scene = dynamic_cast<const Scene *>(&node)) return scene;
    return node.getScene();
}

} // namespace

struct ScenePhysics::Impl {
    struct Setting {
        uint32_t key;
        Configure apply;
    };

    struct Description {
        Node *node;
        Kind kind;
        uint32_t tag;
        Initialize initialize;
        std::vector<Setting> settings;
        NativeObject native;
        Id jointTarget{0};
        bool enabled{false};
        bool visible{false};
        bool removed{false};
        bool failed{false};
    };

    ScenePhysics &owner;
    Scene &scene;
    std::shared_ptr<Lifetime> token;
    std::unique_ptr<World> world;
    std::map<Id, Description> descriptions;
    std::unordered_map<uint32_t, Id> nativeIds;
    std::vector<IntrusivePtr<Node>> eventPins;
    EventCallback callback;
    Id nextId{1};
    uint64_t generation{1};
    double accumulator{0.0};
    bool active{false};
    bool dispatching{false};
    bool stepping{false};
    bool flushing{false};

    Impl(ScenePhysics &owner, Scene &scene) : owner(owner), scene(scene), token(std::make_shared<Lifetime>(Lifetime{&owner})) {}

    bool attached(const Description &entry) const {
        return entry.node && sceneForNode(*entry.node) == &scene;
    }

    Description *lookup(Id id, uint64_t requestedGeneration) {
        if (generation != requestedGeneration) return nullptr;
        const auto iter = descriptions.find(id);
        if (iter == descriptions.end() || iter->second.removed || !attached(iter->second)) return nullptr;
        return &iter->second;
    }

    void releaseNative(Description &entry) {
        entry.visible = false;
        if (!entry.native.object) return;
        auto native = std::exchange(entry.native, {});
        nativeIds.erase(native.nativeId);
        if (std::exchange(entry.enabled, false)) native.object->onDisable();
        native.object->onDestroy();
    }

    void retire(Description &entry, bool remove) {
        entry.visible = false;
        nativeIds.erase(entry.native.nativeId);
        entry.removed = entry.removed || remove;
    }

    void invalidateDependents(Id body) {
        for (auto &[id, entry] : descriptions) {
            if (entry.kind == Kind::Joint && entry.jointTarget == body) retire(entry, false);
        }
    }

    uint32_t targetNativeId(const Description &entry) const {
        const auto target = descriptions.find(entry.jointTarget);
        return target != descriptions.end() && target->second.visible ? target->second.native.nativeId : 0;
    }

    void pin(Node &node) {
        if (&node != &scene &&
            std::none_of(eventPins.begin(), eventPins.end(), [&](const auto &p) { return p.get() == &node; })) {
            eventPins.emplace_back(&node);
        }
    }

    bool mount(Id id, Description &entry) {
        if (!active || entry.removed || entry.failed || entry.native.object || !attached(entry)) return false;
        const uint32_t targetId = targetNativeId(entry);
        if (entry.jointTarget && !targetId) return false;
        if (dispatching) pin(*entry.node);
        try {
            entry.native = entry.initialize(owner, *world, *entry.node);
            if (!entry.native.object || !entry.native.nativeId) {
                releaseNative(entry);
                entry.failed = true;
                return false;
            }
            for (const auto &setting : entry.settings) setting.apply(*entry.native.object);
            if (targetId) {
                auto *joint = dynamic_cast<IBaseJoint *>(entry.native.object.get());
                if (!joint) {
                    releaseNative(entry);
                    entry.failed = true;
                    return false;
                }
                joint->setConnectedBody(targetId);
            }
            entry.native.object->onEnable();
            entry.enabled = true;
            nativeIds.emplace(entry.native.nativeId, id);
            entry.visible = true;
            return true;
        } catch (const std::exception &error) {
            CCLOGERROR("3D physics could not initialize a scene object: %s", error.what());
        } catch (...) {
            CCLOGERROR("3D physics could not initialize a scene object");
        }
        releaseNative(entry);
        entry.failed = true;
        return false;
    }

    void forgetUnregisteredNode(Node *node) {
        if (!node || node->_registeredPhysics3D != &owner) return;
        const bool stillRegistered = std::any_of(descriptions.begin(), descriptions.end(),
            [node](const auto &entry) { return entry.second.node == node && !entry.second.removed; });
        if (!stillRegistered) node->_registeredPhysics3D = nullptr;
    }

    void flush() {
        if (dispatching || flushing) return;
        flushing = true;
        for (const auto kind : releaseOrder) {
            for (auto &[id, entry] : descriptions) {
                if (entry.kind == kind && (!active || !entry.visible)) releaseNative(entry);
            }
        }
        for (auto iter = descriptions.begin(); iter != descriptions.end();) {
            if (!iter->second.removed) {
                ++iter;
            } else {
                auto *node = iter->second.node;
                iter = descriptions.erase(iter);
                forgetUnregisteredNode(node);
            }
        }
        if (active) {
            for (const auto kind : buildOrder) {
                for (auto &[id, entry] : descriptions) {
                    if (entry.kind == kind) mount(id, entry);
                }
            }
        } else {
            world.reset();
        }
        flushing = false;
    }

    Id fromNative(uint32_t nativeId) const {
        if (!active || !nativeId) return 0;
        const auto iter = nativeIds.find(nativeId);
        return iter == nativeIds.end() ? 0 : iter->second;
    }

    std::vector<Event> copyEvents() const {
        std::vector<Event> events;
        auto append = [&](Event::Type type, ETouchState state, uint32_t first, uint32_t second) -> Event * {
            const auto a = fromNative(first);
            const auto b = fromNative(second);
            if (!a || !b) return nullptr;
            return &events.emplace_back(Event{type, state, a, b, {}, {}});
        };
        for (const auto &pair : world->getContactEventPairs()) {
            if (auto *event = append(Event::Type::Contact, pair->state, pair->shapeA, pair->shapeB)) {
                event->contacts.assign(pair->contacts.begin(), pair->contacts.end());
            }
        }
        for (const auto &pair : world->getTriggerEventPairs()) {
            append(Event::Type::Trigger, pair->state, pair->shapeA, pair->shapeB);
        }
        for (const auto &pair : world->getCCTShapeEventPairs()) {
            if (auto *event = append(Event::Type::ControllerContact, ETouchState::STAY, pair->cct, pair->shape)) {
                event->controllerContacts.assign(pair->contacts.begin(), pair->contacts.end());
            }
        }
        for (const auto &pair : world->getCCTTriggerEventPairs()) {
            append(Event::Type::ControllerTrigger, pair->state, pair->cct, pair->shape);
        }
        return events;
    }
};

ScenePhysics::ScenePhysics(Scene &scene) : _impl(std::make_unique<Impl>(*this, scene)) {}

ScenePhysics::~ScenePhysics() {
    _impl->token->context = nullptr;
    deactivate();
    for (auto &[id, entry] : _impl->descriptions) {
        if (entry.node && entry.node->_registeredPhysics3D == this) entry.node->_registeredPhysics3D = nullptr;
    }
}

std::weak_ptr<ScenePhysics::Lifetime> ScenePhysics::lifetime() const {
    return _impl->token;
}

uint64_t ScenePhysics::generation() const {
    return _impl->generation;
}

World *ScenePhysics::world() const {
    return _impl->active ? _impl->world.get() : nullptr;
}

ScenePhysics::Id ScenePhysics::addObject(Node &node, Kind kind, uint32_t typeTag, Initialize initialize) {
    if (!initialize || !typeTag || sceneForNode(node) != &_impl->scene) return 0;
    if (auto *other = node._registeredPhysics3D; other && other != this) {
        other->onHierarchyChanged();
        if (node._registeredPhysics3D) return 0;
    }
    if ((kind == Kind::Body || kind == Kind::Controller) &&
        (findObject(node, Kind::Body) || findObject(node, Kind::Controller))) return 0;
    const auto id = _impl->nextId++;
    const auto iter = _impl->descriptions.emplace(id, Impl::Description{&node, kind, typeTag, std::move(initialize)}).first;
    node._registeredPhysics3D = this;
    if (_impl->active && !_impl->mount(id, iter->second)) {
        _impl->retire(iter->second, true);
        _impl->flush();
        return 0;
    }
    return id;
}

bool ScenePhysics::removeObject(Id id, uint64_t requestedGeneration) {
    auto *entry = _impl->lookup(id, requestedGeneration);
    if (!entry) return false;
    _impl->retire(*entry, true);
    if (entry->kind == Kind::Body) _impl->invalidateDependents(id);
    _impl->flush();
    return true;
}

bool ScenePhysics::hasObject(Id id, uint64_t requestedGeneration) const {
    const auto *entry = _impl->lookup(id, requestedGeneration);
    return entry && (_impl->active ? entry->visible : true);
}

ILifecycle *ScenePhysics::object(Id id, uint64_t requestedGeneration) const {
    const auto *entry = _impl->lookup(id, requestedGeneration);
    return _impl->active && entry && entry->visible ? entry->native.object.get() : nullptr;
}

uint32_t ScenePhysics::typeTag(Id id, uint64_t requestedGeneration) const {
    const auto *entry = _impl->lookup(id, requestedGeneration);
    return entry ? entry->tag : 0;
}

ScenePhysics::Id ScenePhysics::findObject(const Node &node, Kind kind, size_t index) const {
    if (sceneForNode(node) != &_impl->scene) return 0;
    for (const auto &[id, entry] : _impl->descriptions) {
        if (!entry.removed && entry.node == &node && entry.kind == kind && index-- == 0) return id;
    }
    return 0;
}

ScenePhysics::Id ScenePhysics::findNativeObject(uint32_t nativeId) const {
    return _impl->fromNative(nativeId);
}

bool ScenePhysics::configure(Id id, uint64_t requestedGeneration, uint32_t key, Configure configure) {
    auto *entry = _impl->lookup(id, requestedGeneration);
    if (!entry || !configure) return false;
    if (entry->visible) configure(*entry->native.object);
    std::erase_if(entry->settings, [key](const auto &setting) { return setting.key == key; });
    entry->settings.push_back({key, std::move(configure)});
    return true;
}

bool ScenePhysics::setJointTarget(Id id, uint64_t requestedGeneration, Id body) {
    auto *joint = _impl->lookup(id, requestedGeneration);
    if (!joint || joint->kind != Kind::Joint) return false;
    if (body) {
        const auto *target = _impl->lookup(body, requestedGeneration);
        if (!target || target->kind != Kind::Body || target->node == joint->node) return false;
    }
    joint->jointTarget = body;
    const auto nativeId = _impl->targetNativeId(*joint);
    if (joint->visible && (!body || nativeId)) {
        auto *nativeJoint = dynamic_cast<IBaseJoint *>(joint->native.object.get());
        if (!nativeJoint) return false;
        nativeJoint->setConnectedBody(nativeId);
    } else {
        _impl->retire(*joint, false);
        _impl->flush();
    }
    return true;
}

void ScenePhysics::setEventCallback(EventCallback callback) {
    _impl->callback = std::move(callback);
}

bool ScenePhysics::activate() {
    if (_impl->active) return true;
    if (_impl->world || _impl->dispatching) return false;
    try {
        _impl->world = std::make_unique<World>();
    } catch (const std::exception &error) {
        CCLOGERROR("3D physics could not create the active world: %s", error.what());
        return false;
    }
    _impl->active = true;
    resetTime();
    for (auto &[id, entry] : _impl->descriptions) entry.failed = false;
    onHierarchyChanged();
    return true;
}

void ScenePhysics::deactivate() {
    if (_impl->active) {
        _impl->active = false;
        ++_impl->generation;
        _impl->callback = {};
        resetTime();
        for (auto &[id, entry] : _impl->descriptions) _impl->retire(entry, false);
    }
    _impl->flush();
}

void ScenePhysics::resetTime() {
    _impl->accumulator = 0.0;
}

void ScenePhysics::onHierarchyChanged() {
    for (auto &[id, entry] : _impl->descriptions) {
        if (!entry.node) continue;
        const auto *scene = sceneForNode(*entry.node);
        if (scene == &_impl->scene) continue;
        _impl->retire(entry, scene != nullptr);
        if (entry.kind == Kind::Body) _impl->invalidateDependents(id);
        if (scene) _impl->forgetUnregisteredNode(entry.node);
    }
    _impl->flush();
}

void ScenePhysics::onNodeDestroyed(Node &node) {
    for (auto &[id, entry] : _impl->descriptions) {
        if (entry.node != &node) continue;
        _impl->retire(entry, true);
        entry.node = nullptr;
        if (entry.kind == Kind::Body) _impl->invalidateDependents(id);
    }
    node._registeredPhysics3D = nullptr;
    _impl->flush();
}

void ScenePhysics::onSubtreeAttached(Node &root, Scene &destination) {
    std::vector<ScenePhysics *> previousContexts;
    auto collect = [&](const auto &walk, Node &node) -> void {
        auto *context = node._registeredPhysics3D;
        if (context && &context->_impl->scene != &destination &&
            std::find(previousContexts.begin(), previousContexts.end(), context) == previousContexts.end()) {
            previousContexts.push_back(context);
        }
        for (auto *child : node.getChildren()) walk(walk, *child);
    };
    collect(collect, root);
    for (auto *context : previousContexts) context->onHierarchyChanged();
}

void ScenePhysics::step(float dt, bool paused) {
    if (!_impl->active || _impl->stepping) return;
    if (paused) {
        resetTime();
        return;
    }
    _impl->stepping = true;
    onHierarchyChanged();
    auto &world = *_impl->world;
    world.syncSceneToPhysics();
    const float fixedStep = world.getFixedTimeStep();
    if (std::isfinite(dt) && dt > 0.0F) _impl->accumulator += dt;
    if (std::isfinite(fixedStep) && fixedStep > 0.0F && _impl->accumulator >= fixedStep) {
        _impl->accumulator -= fixedStep;
        world.step(fixedStep);
        const auto events = _impl->callback ? _impl->copyEvents() : std::vector<Event>{};
        world.emitEvents();
        if (!events.empty()) {
            for (auto &[id, entry] : _impl->descriptions) {
                if (entry.visible) _impl->pin(*entry.node);
            }
            _impl->dispatching = true;
            const auto current = generation();
            for (const auto &event : events) {
                if (!_impl->active || generation() != current || !_impl->callback ||
                    Director::getInstance()->hasPendingSceneChange() || Director::getInstance()->isPaused()) break;
                if (!object(event.first, current) || !object(event.second, current)) continue;
                auto callback = _impl->callback;
                try {
                    callback(event);
                } catch (const std::exception &error) {
                    CCLOGERROR("3D physics event callback failed: %s", error.what());
                } catch (...) {
                    CCLOGERROR("3D physics event callback failed");
                }
            }
            _impl->dispatching = false;
            _impl->flush();
            auto pins = std::exchange(_impl->eventPins, {});
        }
        if (_impl->active && !Director::getInstance()->hasPendingSceneChange()) _impl->world->syncSceneWithCheck();
    }
    _impl->stepping = false;
}

} // namespace cc::physics::host
