#include "scripting/lua-bindings/manual/physics/cclua_physics.h"

#include "2d/Scene.h"
#include "base/ccConfig.h"
#include "physics/host/ScenePhysics.h"
#include "scripting/lua-bindings/manual/lua_conversion/lua_conversion.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace cc::physics::binding {
using host::ScenePhysics;
using Id = ScenePhysics::Id;
using Kind = ScenePhysics::Kind;

enum class Class : uint32_t {
    Invalid,
#define PHYSICS_LUA_CLASS(Name) Name,
#include "scripting/lua-bindings/auto/cclua_physics_classes.inc"
#undef PHYSICS_LUA_CLASS
};

constexpr const char* className(Class type) {
    switch (type) {
#define PHYSICS_LUA_CLASS(Name) case Class::Name: return #Name;
#include "scripting/lua-bindings/auto/cclua_physics_classes.inc"
#undef PHYSICS_LUA_CLASS
        default: return nullptr;
    }
}

constexpr const char* metatable(Class type) {
    switch (type) {
#define PHYSICS_LUA_CLASS(Name) case Class::Name: return "cc.physics." #Name;
#include "scripting/lua-bindings/auto/cclua_physics_classes.inc"
#undef PHYSICS_LUA_CLASS
        default: return nullptr;
    }
}

struct CookedGeometry;

struct Handle {
    std::weak_ptr<ScenePhysics::Lifetime> lifetime;
    uint64_t generation;
    Class type;
    Id id{0};
    std::shared_ptr<CookedGeometry> resource;
};

struct HandleStorage {
    bool constructed{false};
    alignas(Handle) unsigned char value[sizeof(Handle)];

    Handle* handle() { return std::launder(reinterpret_cast<Handle*>(value)); }
};

bool hasMetatable(lua_State* state, int index, const char* name) {
    if (!name || lua_type(state, index) != LUA_TUSERDATA || !lua_getmetatable(state, index)) return false;
    luaL_getmetatable(state, name);
    const bool match = lua_rawequal(state, -1, -2) != 0;
    lua_pop(state, 2);
    return match;
}

Handle& getHandle(lua_State* state, int index, Class type = Class::Invalid) {
    if (lua_type(state, index) != LUA_TUSERDATA || lua_objlen(state, index) != sizeof(HandleStorage))
        throw std::invalid_argument("expected a physics handle");
    if (type == Class::Invalid) {
        for (uint32_t value = 1; className(static_cast<Class>(value)); ++value) {
            const auto candidate = static_cast<Class>(value);
            if (hasMetatable(state, index, metatable(candidate))) {
                type = candidate;
                break;
            }
        }
        if (type == Class::Invalid) throw std::invalid_argument("expected a physics handle");
    } else if (!hasMetatable(state, index, metatable(type))) {
        throw std::invalid_argument(metatable(type));
    }

    auto& storage = *static_cast<HandleStorage*>(lua_touserdata(state, index));
    if (!storage.constructed || storage.handle()->type != type)
        throw std::invalid_argument("invalid physics handle");
    return *storage.handle();
}

int pushHandle(lua_State* state, Handle handle) {
    const auto* name = metatable(handle.type);
    if (!name) {
        lua_pushnil(state);
        return 1;
    }
    auto* storage = new (lua_newuserdata(state, sizeof(HandleStorage))) HandleStorage;
    new (storage->value) Handle(std::move(handle));
    storage->constructed = true;
    luaL_getmetatable(state, name);
    lua_setmetatable(state, -2);
    return 1;
}

int pushObject(lua_State* state, ScenePhysics& context, Id id) {
    const auto generation = context.generation();
    const auto type = id ? static_cast<Class>(context.typeTag(id, generation)) : Class::Invalid;
    return pushHandle(state, {context.lifetime(), generation, type, id});
}

int collectHandle(lua_State* state) {
    auto& storage = *static_cast<HandleStorage*>(lua_touserdata(state, 1));
    if (storage.constructed) {
        storage.constructed = false;
        std::destroy_at(storage.handle());
    }
    return 0;
}

ScenePhysics* currentContext(const Handle& handle) {
    const auto lifetime = handle.lifetime.lock();
    auto* context = lifetime ? lifetime->context : nullptr;
    return context && context->generation() == handle.generation ? context : nullptr;
}

ScenePhysics& requireContext(const Handle& handle) {
    auto* context = currentContext(handle);
    if (!context) throw std::invalid_argument("physics handle has expired");
    return *context;
}

World& requireWorld(ScenePhysics& context) {
    auto* world = context.world();
    if (!world) throw std::invalid_argument("the 3D physics scene is inactive");
    return *world;
}

ScenePhysics& requireWorldHandle(lua_State* state) {
    auto& context = requireContext(getHandle(state, 1, Class::World));
    requireWorld(context);
    return context;
}

template <class T>
T& requireNode(lua_State* state, int index, const char* name) {
    T* result = nullptr;
    if (!lua::binding_read<T*>::template F<true>(state, index, &result) || !result)
        throw std::invalid_argument(name);
    return *result;
}

template <class T>
T read(lua_State* state, int index) {
    if constexpr (std::is_same_v<T, bool>) {
        if (lua_type(state, index) == LUA_TBOOLEAN) return lua_toboolean(state, index) != 0;
        throw std::invalid_argument("expected a boolean");
    } else if constexpr (std::is_enum_v<T>) {
        const auto raw = read<std::underlying_type_t<T>>(state, index);
        if constexpr (std::is_same_v<T, ERigidBodyType>) {
            if (raw != static_cast<uint8_t>(ERigidBodyType::DYNAMIC) && raw != static_cast<uint8_t>(ERigidBodyType::STATIC)
                && raw != static_cast<uint8_t>(ERigidBodyType::KINEMATIC))
                throw std::invalid_argument("invalid rigid body type");
        } else if constexpr (std::is_same_v<T, EAxisDirection>) {
            if (raw > 2) throw std::invalid_argument("invalid axis direction");
        } else if constexpr (std::is_same_v<T, EShapeFilterFlag>) {
            if (raw > 15) throw std::invalid_argument("invalid shape filter flags");
        } else if constexpr (std::is_same_v<T, EPhysicsDrawFlags>) {
            if (raw > 7) throw std::invalid_argument("invalid draw flags");
        }
        return static_cast<T>(raw);
    } else {
        static_assert(std::is_arithmetic_v<T>);
        if (lua_type(state, index) != LUA_TNUMBER)
            throw std::invalid_argument("expected a number");
        const auto value = lua_tonumber(state, index);
        if (!std::isfinite(value) || value < std::numeric_limits<T>::lowest() || value > std::numeric_limits<T>::max()
            || (std::is_integral_v<T> && std::trunc(value) != value))
            throw std::invalid_argument("number is outside the allowed range");
        return static_cast<T>(value);
    }
}

template <class T>
T optional(lua_State* state, int index, T fallback) {
    return lua_isnoneornil(state, index) ? fallback : read<T>(state, index);
}

template <class F>
void field(lua_State* state, int index, const char* name, F apply) {
    if (index < 0) index = lua_gettop(state) + index + 1;
    lua_pushstring(state, name);
    lua_rawget(state, index);
    apply();
    lua_pop(state, 1);
}

Vec3 readVec3(lua_State* state, int index) {
    if (!lua_istable(state, index)) throw std::invalid_argument("expected an x/y/z vector table");
    Vec3 value;
    field(state, index, "x", [&] { value.x = read<float>(state, -1); });
    field(state, index, "y", [&] { value.y = read<float>(state, -1); });
    field(state, index, "z", [&] { value.z = read<float>(state, -1); });
    return value;
}

template <class T>
int push(lua_State* state, const T& value) {
    if constexpr (std::is_same_v<T, bool>) {
        lua_pushboolean(state, value);
    } else if constexpr (std::is_enum_v<T> || std::is_arithmetic_v<T>) {
        lua_pushnumber(state, static_cast<lua_Number>(value));
    } else {
        lua::native_to_luaval(state, value);
    }
    return 1;
}

template <class T>
void setField(lua_State* state, const char* name, const T& value) {
    push(state, value);
    lua_setfield(state, -2, name);
}

int push(lua_State* state, const geometry::AABB& value) {
    lua_createtable(state, 0, 2);
    setField(state, "center", value.center);
    setField(state, "halfExtents", value.halfExtents);
    return 1;
}

int push(lua_State* state, const geometry::Sphere& value) {
    lua_createtable(state, 0, 2);
    setField(state, "center", value.center);
    setField(state, "radius", value.radius);
    return 1;
}

template <int (*Function)(lua_State*)>
int checked(lua_State* state) {
    try {
        return Function(state);
    } catch (const std::exception& error) {
        lua_pushstring(state, error.what());
    }
    return lua_error(state);
}

template <class C> constexpr Class classFor();
#define PHYSICS_LUA_CLASS(Name) template <> constexpr Class classFor<Name>() { return Class::Name; }
#include "scripting/lua-bindings/auto/cclua_physics_classes.inc"
#undef PHYSICS_LUA_CLASS

enum class IndexRule { None, LinearLimit, JointMode, Flags, Positive, CollisionMatrix, Material };

template <class... Args, size_t... I>
auto readArgs(lua_State* state, std::index_sequence<I...>) {
    if (lua_gettop(state) != 1 + static_cast<int>(sizeof...(Args)))
        throw std::invalid_argument("incorrect number of physics arguments");
    return std::tuple<std::remove_cvref_t<Args>...>{read<std::remove_cvref_t<Args>>(state, 2 + static_cast<int>(I))...};
}

template <auto Method, uint32_t Key, IndexRule Rule, class Signature = decltype(Method)>
struct MethodCall;

template <class C, class R, class... Args, R(C::*Method)(Args...), uint32_t Key, IndexRule Rule>
struct MethodCall<Method, Key, Rule, R(C::*)(Args...)> {
    static int call(lua_State* state) {
        auto& handle = getHandle(state, 1, classFor<C>());
        auto& context = requireContext(handle);
        auto args = readArgs<Args...>(state, std::index_sequence_for<Args...>{});
        auto key = Key;
        if constexpr (Rule == IndexRule::LinearLimit || Rule == IndexRule::JointMode) {
            constexpr uint32_t size = Rule == IndexRule::LinearLimit ? 3 : 6;
            const auto index = std::get<0>(args);
            if (index >= size) throw std::invalid_argument("joint axis is out of range");
            if constexpr (Rule == IndexRule::LinearLimit) {
                if (std::get<1>(args) > std::get<2>(args)) throw std::invalid_argument("invalid joint limit range");
            } else if (std::get<1>(args) > 2) {
                throw std::invalid_argument("invalid joint mode");
            }
            key += index;
        } else if constexpr (Rule == IndexRule::Flags) {
            key += static_cast<uint32_t>(std::get<0>(args));
        } else if constexpr (Rule == IndexRule::Positive) {
            if (std::get<0>(args) <= 0) throw std::invalid_argument("fixed step must be positive");
        } else if constexpr (Rule == IndexRule::CollisionMatrix) {
            if (std::get<0>(args) >= 32) throw std::invalid_argument("collision group index is out of range");
        } else if constexpr (Rule == IndexRule::Material) {
            if (std::get<1>(args) < 0 || std::get<2>(args) < 0 || std::get<3>(args) < 0
                || std::get<3>(args) > 1 || std::get<4>(args) > 3 || std::get<5>(args) > 3)
                throw std::invalid_argument("invalid physics material");
        }

        if constexpr (std::is_same_v<C, World>) {
            auto& world = requireWorld(context);
            if constexpr (std::is_void_v<R>) {
                std::apply([&](auto... arg) { (world.*Method)(arg...); }, args);
                return 0;
            } else {
                return push(state, std::apply([&](auto... arg) { return (world.*Method)(arg...); }, args));
            }
        } else if constexpr (Key != 0) {
            const bool applied = context.configure(handle.id, handle.generation, key, [args](ILifecycle& native) {
                auto& object = dynamic_cast<C&>(native);
                std::apply([&](auto... arg) { (object.*Method)(arg...); }, args);
            });
            if (!applied) throw std::invalid_argument("physics object is unavailable");
            return 0;
        } else {
            auto* object = dynamic_cast<C*>(context.object(handle.id, handle.generation));
            if (!object) throw std::invalid_argument("physics object is unavailable");
            if constexpr (std::is_void_v<R>) {
                std::apply([&](auto... arg) { (object->*Method)(arg...); }, args);
                return 0;
            } else {
                using Value = std::remove_cvref_t<R>;
                const Value value = std::apply([&](auto... arg) -> R { return (object->*Method)(arg...); }, args);
                return push(state, value);
            }
        }
    }
};

template <class R, R(World::*Method)() const, uint32_t Key, IndexRule Rule>
struct MethodCall<Method, Key, Rule, R(World::*)() const> {
    static int call(lua_State* state) {
        if (lua_gettop(state) != 1) throw std::invalid_argument("incorrect number of physics arguments");
        return push(state, (requireWorld(requireWorldHandle(state)).*Method)());
    }
};

template <auto Method, uint32_t Key, IndexRule Rule>
int callMethod(lua_State* state) {
    return MethodCall<Method, Key, Rule>::call(state);
}

#include "scripting/lua-bindings/auto/cclua_physics_methods.inc"

int handleValid(lua_State* state) {
    const auto& handle = getHandle(state, 1);
    auto* context = currentContext(handle);
    return push(state, context && (handle.type == Class::World || handle.type == Class::CookedGeometry
        ? context->world() != nullptr : context->hasObject(handle.id, handle.generation)));
}

int equalHandles(lua_State* state) {
    const auto& left = getHandle(state, 1);
    const auto& right = getHandle(state, 2);
    return push(state, !left.lifetime.owner_before(right.lifetime) && !right.lifetime.owner_before(left.lifetime)
        && left.generation == right.generation && left.type == right.type && left.id == right.id
        && left.resource == right.resource);
}

int removeHandle(lua_State* state) {
    const auto& handle = getHandle(state, 1);
    auto* context = currentContext(handle);
    return push(state, context && handle.id && context->removeObject(handle.id, handle.generation));
}

int enableScene(lua_State* state) {
    return push(state, requireNode<Scene>(state, 1, "expected a Scene").enablePhysics3D());
}

int sceneWorld(lua_State* state) {
    auto* context = requireNode<Scene>(state, 1, "expected a Scene").getPhysics3DContext();
    if (!context || !context->world()) {
        lua_pushnil(state);
        return 1;
    }
    return pushHandle(state, {context->lifetime(), context->generation(), Class::World});
}

template <class T>
int create(lua_State* state, ScenePhysics& context, int nodeIndex, Kind kind) {
    auto& node = requireNode<Node>(state, nodeIndex, "expected a Node");
    const auto type = classFor<T>();
    ScenePhysics::Initialize initialize;
    if constexpr (std::is_same_v<T, RigidBody>) {
        const auto body = read<ERigidBodyType>(state, nodeIndex + 1);
        const auto group = optional<uint32_t>(state, nodeIndex + 2, 1);
        if (!std::has_single_bit(group)) throw std::invalid_argument("initial group must select one collision layer");
        initialize = [body, group](ScenePhysics&, World&, Node& target) {
            auto object = std::make_unique<RigidBody>();
            object->initialize(&target, body, group);
            const auto nativeId = object->getObjectID();
            return ScenePhysics::NativeObject{std::move(object), nativeId};
        };
    } else if constexpr (std::is_same_v<T, BoxCharacterController> || std::is_same_v<T, CapsuleCharacterController>) {
        initialize = [](ScenePhysics&, World&, Node& target) {
            auto object = std::make_unique<T>();
            if (!object->initialize(&target)) return ScenePhysics::NativeObject{};
            const auto nativeId = object->getObjectID();
            return ScenePhysics::NativeObject{std::move(object), nativeId};
        };
    } else {
        initialize = [](ScenePhysics&, World&, Node& target) {
            auto object = std::make_unique<T>();
            object->initialize(&target);
            const auto nativeId = object->getObjectID();
            return ScenePhysics::NativeObject{std::move(object), nativeId};
        };
    }
    const Id id = context.addObject(node, kind, static_cast<uint32_t>(type), std::move(initialize));
    return pushObject(state, context, id);
}

template <class T, Kind KindValue>
int createInScene(lua_State* state) {
    const int sceneIndex = lua_istable(state, 1) ? 2 : 1;
    auto& scene = requireNode<Scene>(state, sceneIndex, "expected a Scene");
    auto* context = scene.getPhysics3DContext();
    if (!context) throw std::invalid_argument("enable 3D physics for the scene first");
    return create<T>(state, *context, sceneIndex + 1, KindValue);
}

int createBody(lua_State* state) {
    return create<RigidBody>(state, requireWorldHandle(state), 2, Kind::Body);
}

int createShape(lua_State* state) {
    auto& context = requireWorldHandle(state);
    switch (static_cast<Class>(read<uint32_t>(state, 3))) {
        case Class::SphereShape: return create<SphereShape>(state, context, 2, Kind::Shape);
        case Class::BoxShape: return create<BoxShape>(state, context, 2, Kind::Shape);
        case Class::CapsuleShape: return create<CapsuleShape>(state, context, 2, Kind::Shape);
        case Class::PlaneShape: return create<PlaneShape>(state, context, 2, Kind::Shape);
        case Class::TrimeshShape: return create<TrimeshShape>(state, context, 2, Kind::Shape);
        case Class::CylinderShape: return create<CylinderShape>(state, context, 2, Kind::Shape);
        case Class::ConeShape: return create<ConeShape>(state, context, 2, Kind::Shape);
        case Class::TerrainShape: return create<TerrainShape>(state, context, 2, Kind::Shape);
        default: throw std::invalid_argument("invalid shape type");
    }
}

int createJoint(lua_State* state) {
    auto& context = requireWorldHandle(state);
    switch (static_cast<Class>(read<uint32_t>(state, 3))) {
        case Class::RevoluteJoint: return create<RevoluteJoint>(state, context, 2, Kind::Joint);
        case Class::SphericalJoint: return create<SphericalJoint>(state, context, 2, Kind::Joint);
        case Class::FixedJoint: return create<FixedJoint>(state, context, 2, Kind::Joint);
        case Class::GenericJoint: return create<GenericJoint>(state, context, 2, Kind::Joint);
        default: throw std::invalid_argument("invalid joint type");
    }
}

int createController(lua_State* state) {
    auto& context = requireWorldHandle(state);
    switch (static_cast<Class>(read<uint32_t>(state, 3))) {
        case Class::CapsuleCharacterController: return create<CapsuleCharacterController>(state, context, 2, Kind::Controller);
        case Class::BoxCharacterController: return create<BoxCharacterController>(state, context, 2, Kind::Controller);
        default: throw std::invalid_argument("invalid character controller type");
    }
}

int findObject(lua_State* state) {
    auto& context = requireWorldHandle(state);
    const auto& node = requireNode<Node>(state, 2, "expected a Node");
    const auto kind = read<uint32_t>(state, 3);
    const auto index = optional<uint32_t>(state, 4, 1);
    if (kind > static_cast<uint32_t>(Kind::Controller) || !index)
        throw std::invalid_argument("invalid physics object kind or index");
    return pushObject(state, context, context.findObject(node, static_cast<Kind>(kind), index - 1));
}

int connectJoint(lua_State* state) {
    const auto& joint = getHandle(state, 1);
    auto& context = requireContext(joint);
    Id target = 0;
    if (!lua_isnoneornil(state, 2)) {
        const auto& body = getHandle(state, 2, Class::RigidBody);
        if (currentContext(body) != &context || !context.hasObject(body.id, body.generation))
            throw std::invalid_argument("connected rigid body must belong to the same active generation");
        target = body.id;
    }
    if (!context.setJointTarget(joint.id, joint.generation, target))
        throw std::invalid_argument("joint or connected rigid body is unavailable");
    return 0;
}

RaycastOptions readQuery(lua_State* state, int index) {
    if (!lua_istable(state, index)) throw std::invalid_argument("expected a query options table");
    RaycastOptions options;
    field(state, index, "origin", [&] { options.origin = readVec3(state, -1); });
    field(state, index, "unitDir", [&] { options.unitDir = readVec3(state, -1); });
    field(state, index, "distance", [&] { options.distance = optional(state, -1, options.distance); });
    field(state, index, "mask", [&] { options.mask = optional(state, -1, options.mask); });
    field(state, index, "queryTrigger", [&] { options.queryTrigger = optional(state, -1, options.queryTrigger); });
    const auto& direction = options.unitDir;
    const auto length = std::hypot(double(direction.x), double(direction.y), double(direction.z));
    if (length <= 0 || options.distance <= 0) throw std::invalid_argument("query direction and distance must be positive");
    options.unitDir = Vec3(float(direction.x / length), float(direction.y / length), float(direction.z / length));
    return options;
}

float positive(lua_State* state, int index) {
    const auto value = read<float>(state, index);
    if (value <= 0) throw std::invalid_argument("expected a positive dimension");
    return value;
}

std::array<float, 4> orientation(lua_State* state, int first) {
    std::array<float, 4> rotation{1, 0, 0, 0};
    if (lua_isnoneornil(state, first)) return rotation;
    double length = 0;
    for (size_t component = 0; component < rotation.size(); ++component) {
        auto& value = rotation[component];
        value = read<float>(state, first + static_cast<int>(component));
        length = std::hypot(length, double(value));
    }
    if (length <= 0) throw std::invalid_argument("invalid query orientation");
    for (auto& value : rotation) value = float(value / length);
    return rotation;
}

void pushHit(lua_State* state, ScenePhysics& context, const RaycastResult& result) {
    lua_createtable(state, 0, 4);
    setField(state, "hitPoint", result.hitPoint);
    setField(state, "hitNormal", result.hitNormal);
    setField(state, "distance", result.distance);
    pushObject(state, context, context.findNativeObject(result.shape));
    lua_setfield(state, -2, "shape");
}

enum class Query { Ray, Box, Sphere, Capsule };

template <Query Geometry, bool Closest>
int query(lua_State* state) {
    auto& context = requireWorldHandle(state);
    auto& world = requireWorld(context);
    auto options = readQuery(state, 2);
    bool hit;
    if constexpr (Geometry == Query::Ray) {
        hit = Closest ? world.raycastClosest(options) : world.raycast(options);
    } else if constexpr (Geometry == Query::Box) {
        const auto rotation = orientation(state, 6);
        const auto x = positive(state, 3), y = positive(state, 4), z = positive(state, 5);
        hit = Closest ? world.sweepBoxClosest(options, x, y, z, rotation[0], rotation[1], rotation[2], rotation[3])
            : world.sweepBox(options, x, y, z, rotation[0], rotation[1], rotation[2], rotation[3]);
    } else if constexpr (Geometry == Query::Sphere) {
        const auto radius = positive(state, 3);
        hit = Closest ? world.sweepSphereClosest(options, radius) : world.sweepSphere(options, radius);
    } else {
        const auto rotation = orientation(state, 5);
        const auto radius = positive(state, 3), height = positive(state, 4);
        hit = Closest ? world.sweepCapsuleClosest(options, radius, height, rotation[0], rotation[1], rotation[2], rotation[3])
            : world.sweepCapsule(options, radius, height, rotation[0], rotation[1], rotation[2], rotation[3]);
    }
    if constexpr (Closest) {
        if (hit) {
            const auto result = Geometry == Query::Ray ? world.raycastClosestResult() : world.sweepClosestResult();
            pushHit(state, context, result);
        } else {
            lua_pushnil(state);
        }
    } else {
        // The native buffer is reused by the next query. Copy before allocating in Lua.
        std::vector<RaycastResult> snapshot;
        if (hit) {
            const auto& buffer = Geometry == Query::Ray ? world.raycastResult() : world.sweepResult();
            snapshot.assign(buffer.begin(), buffer.end());
        }
        if (snapshot.size() > size_t(std::numeric_limits<int>::max()))
            throw std::length_error("too many physics hits for a Lua table");
        lua_createtable(state, static_cast<int>(snapshot.size()), 0);
        int index = 0;
        for (const auto& result : snapshot) {
            pushHit(state, context, result);
            lua_rawseti(state, -2, ++index);
        }
    }
    return 1;
}

enum class GeometryKind { Convex, Trimesh, Terrain };

struct CookedGeometry {
    using Position = std::array<float, 3>;
    static_assert(sizeof(Position) == 3 * sizeof(float));

    explicit CookedGeometry(GeometryKind name) : kind(name) {}

    uint32_t materialize(ScenePhysics& context) {
        if (nativeId && generation == context.generation()) return nativeId;
        auto& world = requireWorld(context);
        switch (kind) {
            case GeometryKind::Convex: {
                ConvexDesc desc{positions.data(), static_cast<uint32_t>(positions.size())};
                nativeId = world.createConvex(desc);
                break;
            }
            case GeometryKind::Trimesh: {
                TrimeshDesc desc{};
                desc.positions = positions.data();
                desc.positionLength = static_cast<uint32_t>(positions.size());
                std::visit([&](auto& values) {
                    desc.triangles = values.data();
                    desc.triangleLength = static_cast<uint32_t>(values.size() / 3);
                    desc.isU16 = sizeof(typename std::remove_reference_t<decltype(values)>::value_type) == 2;
                }, indices);
                nativeId = world.createTrimesh(desc);
                break;
            }
            case GeometryKind::Terrain: {
                HeightFieldDesc desc{rows, columns, samples.data()};
                nativeId = world.createHeightField(desc);
                break;
            }
        }
        generation = context.generation();
        if (!nativeId) throw std::invalid_argument("could not cook the physics geometry");
        return nativeId;
    }

    GeometryKind kind;
    std::vector<Position> positions;
    std::variant<std::vector<uint16_t>, std::vector<uint32_t>> indices;
    std::vector<int16_t> samples;
    uint32_t rows{0}, columns{0};
    uint64_t generation{0};
    uint32_t nativeId{0};
};

template <class T, class Parse>
auto readArray(lua_State* state, int index, Parse parse) {
    if (!lua_istable(state, index)) throw std::invalid_argument("expected a physics data array");
    const auto size = lua_objlen(state, index);
    if (size > size_t(std::numeric_limits<int>::max()))
        throw std::length_error("physics data array is too large");
    std::vector<T> result;
    result.reserve(size);
    for (size_t element = 0; element < size; ++element) {
        lua_rawgeti(state, index, static_cast<int>(element + 1));
        result.push_back(parse(state, -1));
        lua_pop(state, 1);
    }
    return result;
}

template <GeometryKind Geometry>
int cook(lua_State* state) {
    auto& context = requireWorldHandle(state);
    auto resource = std::make_shared<CookedGeometry>(Geometry);
    if constexpr (Geometry == GeometryKind::Terrain) {
        resource->rows = read<uint32_t>(state, 2);
        resource->columns = read<uint32_t>(state, 3);
        const auto count = uint64_t(resource->rows) * resource->columns;
        if (resource->rows < 2 || resource->columns < 2 || count > std::numeric_limits<int>::max()
            || !lua_istable(state, 4) || lua_objlen(state, 4) != count)
            throw std::invalid_argument("height field samples must match rows and columns");
        resource->samples = readArray<int16_t>(state, 4, read<int16_t>);
    } else {
        resource->positions = readArray<CookedGeometry::Position>(state, 2, [](lua_State* L, int index) {
            const auto value = readVec3(L, index);
            return CookedGeometry::Position{value.x, value.y, value.z};
        });
        constexpr size_t minimum = Geometry == GeometryKind::Convex ? 4 : 3;
        if (resource->positions.size() < minimum) throw std::invalid_argument("not enough vertices to cook");
        if constexpr (Geometry == GeometryKind::Trimesh) {
            const auto vertexCount = resource->positions.size();
            auto indices = readArray<uint32_t>(state, 3, [vertexCount](lua_State* L, int index) {
                const auto vertex = read<uint32_t>(L, index);
                if (!vertex || vertex > vertexCount)
                    throw std::invalid_argument("triangle index is outside the vertex array");
                return vertex - 1;
            });
            if (indices.empty() || indices.size() % 3)
                throw std::invalid_argument("triangle indices must be grouped in triples");
            if (optional(state, 4, false)) {
                if (vertexCount > uint32_t(std::numeric_limits<uint16_t>::max()) + 1)
                    throw std::invalid_argument("16-bit triangle indices cannot address the vertex array");
                resource->indices = std::vector<uint16_t>(indices.begin(), indices.end());
            } else {
                resource->indices = std::move(indices);
            }
        }
    }
    resource->materialize(context);
    return pushHandle(state, {context.lifetime(), context.generation(), Class::CookedGeometry, 0, std::move(resource)});
}

enum class MeshSlot { Mesh, Convex, Terrain };

template <class T, MeshSlot Slot>
int configureGeometry(lua_State* state) {
    const auto& handle = getHandle(state, 1, classFor<T>());
    auto& context = requireContext(handle);
    const auto& resource = getHandle(state, 2, Class::CookedGeometry);
    if (currentContext(resource) != &context)
        throw std::invalid_argument("the cooked geometry belongs to a different scene or generation");
    const auto type = resource.resource->kind;
    const auto validType = Slot == MeshSlot::Mesh ? (type == GeometryKind::Trimesh || type == GeometryKind::Convex)
        : type == (Slot == MeshSlot::Convex ? GeometryKind::Convex : GeometryKind::Terrain);
    if (!validType) throw std::invalid_argument("incompatible cooked geometry");
    std::array<float, 3> scale{1, 1, 1};
    if constexpr (Slot == MeshSlot::Terrain) {
        for (size_t index = 0; index < scale.size(); ++index)
            scale[index] = positive(state, 3 + static_cast<int>(index));
    }
    // Store the cooked source in the component description so scene re-entry can rebuild it.
    auto apply = [lifetime = handle.lifetime, stored = resource.resource, scale](ILifecycle& base) {
        const auto location = lifetime.lock();
        if (!location || !location->context) return;
        const auto nativeId = stored->materialize(*location->context);
        auto& object = dynamic_cast<T&>(base);
        if constexpr (Slot == MeshSlot::Terrain) {
            object.setTerrain(nativeId, scale[0], scale[1], scale[2]);
        } else if constexpr (Slot == MeshSlot::Convex) {
            object.setConvex(nativeId);
        } else {
            object.useConvex(stored->kind == GeometryKind::Convex);
            object.setMesh(nativeId);
        }
    };
    if (!context.configure(handle.id, handle.generation, std::numeric_limits<uint32_t>::max(), std::move(apply)))
        throw std::invalid_argument("physics object is unavailable");
    return 0;
}

struct CallbackEvent {
    ScenePhysics& context;
    const ScenePhysics::Event& event;
};

void pushContact(lua_State* state, const ContactPoint& point) {
    lua_createtable(state, 0, 6);
    setField(state, "position", point.position);
    setField(state, "separation", point.separation);
    setField(state, "normal", point.normal);
    setField(state, "impulse", point.impulse);
    setField(state, "internalFaceIndex0", point.internalFaceIndex0);
    setField(state, "internalFaceIndex1", point.internalFaceIndex1);
}

void pushContact(lua_State* state, const CharacterControllerContact& point) {
    lua_createtable(state, 0, 4);
    setField(state, "worldPosition", point.worldPosition);
    setField(state, "worldNormal", point.worldNormal);
    setField(state, "motionDirection", point.motionDirection);
    setField(state, "motionLength", point.motionLength);
}

template <class T>
void setContacts(lua_State* state, const std::vector<T>& contacts) {
    lua_createtable(state, static_cast<int>(contacts.size()), 0);
    int index = 0;
    for (const auto& point : contacts) {
        pushContact(state, point);
        lua_rawseti(state, -2, ++index);
    }
    lua_setfield(state, -2, "contacts");
}

void pushEvent(lua_State* state, const CallbackEvent& value) {
    const auto& event = value.event;
    lua_createtable(state, 0, 5);
    setField(state, "type", event.type);
    setField(state, "state", event.state);
    pushObject(state, value.context, event.first);
    lua_setfield(state, -2, "first");
    pushObject(state, value.context, event.second);
    lua_setfield(state, -2, "second");
    if (event.type == ScenePhysics::Event::Type::Contact) setContacts(state, event.contacts);
    if (event.type == ScenePhysics::Event::Type::ControllerContact) setContacts(state, event.controllerContacts);
}

} // namespace cc::physics::binding

namespace lua {
template <> struct to_lua<cc::physics::binding::CallbackEvent> {
    static void F(lua_State* state, const cc::physics::binding::CallbackEvent& event) {
        cc::physics::binding::pushEvent(state, event);
    }
};
} // namespace lua

namespace cc::physics::binding {

int listen(lua_State* state) {
    const auto& handle = getHandle(state, 1, Class::World);
    auto& context = requireWorldHandle(state);
    if (lua_isnoneornil(state, 2)) {
        context.setEventCallback({});
        return 0;
    }
    std::function<void(const CallbackEvent&)> callback;
    if (!lua::luaval_to_owned_callback(state, 2, &callback, "cc.physics.World:setEventCallback"))
        throw std::invalid_argument("expected a physics event callback");
    context.setEventCallback([handle, callback = std::move(callback)](const ScenePhysics::Event& event) {
        if (auto* current = currentContext(handle)) callback({*current, event});
    });
    return 0;
}

void functions(lua_State* state, const luaL_Reg* methods) {
    if (methods) luaL_register(state, nullptr, methods);
}

constexpr luaL_Reg worldMethods[] = {
    {"createRigidBody", checked<createBody>},
    {"createShape", checked<createShape>},
    {"createJoint", checked<createJoint>},
    {"createCharacterController", checked<createController>},
    {"findObject", checked<findObject>},
    {"setEventCallback", checked<listen>},
    {"raycast", checked<query<Query::Ray, false>>},
    {"raycastClosest", checked<query<Query::Ray, true>>},
    {"sweepBox", checked<query<Query::Box, false>>},
    {"sweepBoxClosest", checked<query<Query::Box, true>>},
    {"sweepSphere", checked<query<Query::Sphere, false>>},
    {"sweepSphereClosest", checked<query<Query::Sphere, true>>},
    {"sweepCapsule", checked<query<Query::Capsule, false>>},
    {"sweepCapsuleClosest", checked<query<Query::Capsule, true>>},
    {"createConvex", checked<cook<GeometryKind::Convex>>},
    {"createTrimesh", checked<cook<GeometryKind::Trimesh>>},
    {"createHeightField", checked<cook<GeometryKind::Terrain>>},
    {nullptr, nullptr},
};

template <class T, Kind KindValue>
void factory(lua_State* state) {
    lua_pushcfunction(state, (checked<createInScene<T, KindValue>>));
    lua_setfield(state, -2, "create");
}

void createClass(lua_State* state, Class type) {
    luaL_newmetatable(state, metatable(type));
    lua_pushcfunction(state, collectHandle);
    lua_setfield(state, -2, "__gc");
    lua_pushcfunction(state, checked<equalHandles>);
    lua_setfield(state, -2, "__eq");
    lua_pushstring(state, metatable(type));
    lua_setfield(state, -2, "__metatable");
    lua_newtable(state);
    functions(state, generatedMethods(type));
    lua_pushcfunction(state, checked<handleValid>);
    lua_setfield(state, -2, "isValid");
    if (type != Class::World && type != Class::CookedGeometry) {
        lua_pushcfunction(state, checked<removeHandle>);
        lua_setfield(state, -2, "remove");
    }
    switch (type) {
        case Class::World: functions(state, worldMethods); break;
        case Class::RigidBody: factory<RigidBody, Kind::Body>(state); break;
        case Class::SphereShape: factory<SphereShape, Kind::Shape>(state); break;
        case Class::BoxShape: factory<BoxShape, Kind::Shape>(state); break;
        case Class::CapsuleShape: factory<CapsuleShape, Kind::Shape>(state); break;
        case Class::PlaneShape: factory<PlaneShape, Kind::Shape>(state); break;
        case Class::TrimeshShape:
            factory<TrimeshShape, Kind::Shape>(state);
            lua_pushcfunction(state, (checked<configureGeometry<TrimeshShape, MeshSlot::Mesh>>));
            lua_setfield(state, -2, "setMesh");
            break;
        case Class::CylinderShape:
            factory<CylinderShape, Kind::Shape>(state);
            lua_pushcfunction(state, (checked<configureGeometry<CylinderShape, MeshSlot::Convex>>));
            lua_setfield(state, -2, "setConvex");
            break;
        case Class::ConeShape:
            factory<ConeShape, Kind::Shape>(state);
            lua_pushcfunction(state, (checked<configureGeometry<ConeShape, MeshSlot::Convex>>));
            lua_setfield(state, -2, "setConvex");
            break;
        case Class::TerrainShape:
            factory<TerrainShape, Kind::Shape>(state);
            lua_pushcfunction(state, (checked<configureGeometry<TerrainShape, MeshSlot::Terrain>>));
            lua_setfield(state, -2, "setTerrain");
            break;
        case Class::RevoluteJoint: factory<RevoluteJoint, Kind::Joint>(state); break;
        case Class::SphericalJoint: factory<SphericalJoint, Kind::Joint>(state); break;
        case Class::FixedJoint: factory<FixedJoint, Kind::Joint>(state); break;
        case Class::GenericJoint: factory<GenericJoint, Kind::Joint>(state); break;
        case Class::CapsuleCharacterController: factory<CapsuleCharacterController, Kind::Controller>(state); break;
        case Class::BoxCharacterController: factory<BoxCharacterController, Kind::Controller>(state); break;
        default: break;
    }
    if (type >= Class::RevoluteJoint && type <= Class::GenericJoint) {
        lua_pushcfunction(state, checked<connectJoint>);
        lua_setfield(state, -2, "setConnectedBody");
    }
    lua_pushvalue(state, -1);
    lua_setfield(state, -3, "__index");
    lua_setfield(state, -3, className(type));
    lua_pop(state, 1);
}

template <class E>
void enumTable(lua_State* state, const char* name, std::initializer_list<std::pair<const char*, E>> values) {
    lua_createtable(state, 0, static_cast<int>(values.size()));
    for (const auto& [label, value] : values) setField(state, label, value);
    lua_setfield(state, -2, name);
}

constexpr luaL_Reg sceneMethods[] = {
    {"enablePhysics3D", checked<enableScene>},
    {"getPhysics3DWorld", checked<sceneWorld>},
    {nullptr, nullptr},
};

} // namespace cc::physics::binding

int register_cc_physics(lua_State* state) {
    using namespace cc::physics;
    using namespace cc::physics::binding;
    using Class = cc::physics::binding::Class;
    const int top = lua_gettop(state);
    lua_getglobal(state, "cc");
    lua_newtable(state);
    for (uint32_t ordinal = 1; className(static_cast<Class>(ordinal)); ++ordinal)
        createClass(state, static_cast<Class>(ordinal));
    enumTable<ERigidBodyType>(state, "BodyType", {{"Dynamic", ERigidBodyType::DYNAMIC}, {"Static", ERigidBodyType::STATIC},
        {"Kinematic", ERigidBodyType::KINEMATIC}});
    enumTable<Class>(state, "ShapeType", {{"Sphere", Class::SphereShape}, {"Box", Class::BoxShape},
        {"Capsule", Class::CapsuleShape}, {"Plane", Class::PlaneShape}, {"Trimesh", Class::TrimeshShape},
        {"Cylinder", Class::CylinderShape}, {"Cone", Class::ConeShape}, {"Terrain", Class::TerrainShape}});
    enumTable<Class>(state, "JointType", {{"Revolute", Class::RevoluteJoint}, {"Spherical", Class::SphericalJoint},
        {"Fixed", Class::FixedJoint}, {"Generic", Class::GenericJoint}});
    enumTable<Class>(state, "ControllerType", {{"Capsule", Class::CapsuleCharacterController},
        {"Box", Class::BoxCharacterController}});
    enumTable<Kind>(state, "ObjectKind", {{"Body", Kind::Body}, {"Shape", Kind::Shape}, {"Joint", Kind::Joint},
        {"Controller", Kind::Controller}});
    enumTable<EAxisDirection>(state, "AxisDirection", {{"X", EAxisDirection::X_AXIS}, {"Y", EAxisDirection::Y_AXIS},
        {"Z", EAxisDirection::Z_AXIS}});
    enumTable<ETouchState>(state, "TouchState", {{"Enter", ETouchState::ENTER}, {"Stay", ETouchState::STAY},
        {"Exit", ETouchState::EXIT}});
    enumTable<EShapeFilterFlag>(state, "ShapeFilterFlag", {{"None", EShapeFilterFlag::NONE}, {"IsTrigger", EShapeFilterFlag::IS_TRIGGER},
        {"NeedEvent", EShapeFilterFlag::NEED_EVENT}, {"NeedContactData", EShapeFilterFlag::NEED_CONTACT_DATA},
        {"DetectContactCCD", EShapeFilterFlag::DETECT_CONTACT_CCD}});
    enumTable<EPhysicsDrawFlags>(state, "DrawFlags", {{"None", EPhysicsDrawFlags::NONE}, {"WireFrame", EPhysicsDrawFlags::WIRE_FRAME},
        {"Constraint", EPhysicsDrawFlags::CONSTRAINT}, {"AABB", EPhysicsDrawFlags::AABB}});
    using EventType = ScenePhysics::Event::Type;
    enumTable<EventType>(state, "EventType", {{"Contact", EventType::Contact}, {"Trigger", EventType::Trigger},
        {"ControllerContact", EventType::ControllerContact}, {"ControllerTrigger", EventType::ControllerTrigger}});
    lua_setfield(state, -2, "physics");
    lua_getfield(state, LUA_REGISTRYINDEX, "cc.Scene");
    // tolua routes __newindex on class tables to their parent. These methods belong to Scene only.
    if (lua_istable(state, -1)) {
        for (const luaL_Reg* method = sceneMethods; method->name; ++method) {
            lua_pushstring(state, method->name);
            lua_pushcfunction(state, method->func);
            lua_rawset(state, -3);
        }
    }
    lua_settop(state, top);
    return 0;
}
