/****************************************************************************
 Copyright (c) 2020-2023 Xiamen Yaji Software Co., Ltd.

 http://www.cocos.com

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do so,
 subject to the following conditions:

 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
****************************************************************************/

#include "physics/physx/PhysXSharedBody.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>
#include "base/memory/Memory.h"
#include "physics/physx/PhysXInc.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"
#include "physics/physx/joints/PhysXJoint.h"
#include "physics/physx/shapes/PhysXShape.h"

using physx::PxFilterData;
using physx::PxForceMode;
using physx::PxIdentity;
using physx::PxJointActorIndex;
using physx::PxPhysics;
using physx::PxQuat;
using physx::PxRigidActor;
using physx::PxRigidBodyExt;
using physx::PxRigidBodyFlag;
using physx::PxTransform;
using physx::PxVec3;

namespace cc {
namespace physics {
ccstd::unordered_map<Node *, PhysXSharedBody *> PhysXSharedBody::sharedBodesMap;

namespace {

PxTransform makePxPose(const host::NodeTransform &pose) {
    PxTransform transform{PxIdentity};
    pxSetVec3Ext(transform.p, pose.position);
    pxSetQuatExt(transform.q, pose.rotation);
    return transform;
}

PxTransform initialPose(const Node &node) {
    auto pose = makePxPose(host::readNodeTransform(node));
    if (!pose.p.isFinite()) pose.p = PxVec3{PxIdentity};
    if (!pose.q.isUnit()) pose.q = PxQuat{PxIdentity};
    return pose;
}

size_t nodeDepth(const Node &node) {
    size_t depth = 0;
    for (auto *parent = node.getParent(); parent; parent = parent->getParent()) ++depth;
    return depth;
}

bool requiresStaticOrKinematic(const PhysXShape &shape) {
    const auto &geometry = shape.getShape().getGeometry();
    return !shape.isTrigger() &&
           (geometry.getType() == physx::PxGeometryType::ePLANE ||
            geometry.getType() == physx::PxGeometryType::eTRIANGLEMESH ||
            geometry.getType() == physx::PxGeometryType::eHEIGHTFIELD);
}

} // namespace

static int idCounter = 0;
PhysXSharedBody::PhysXSharedBody(
    Node *node,
    PhysXWorld *const world,
    PhysXRigidBody *const body) : _mID(idCounter++),
                                  _mRef(0),
                                  _mType(ERigidBodyType::STATIC),
                                  _mIsStatic(true),
                                  _mIndex(-1),
                                  _mFilterData(1, 1, 1, 0),
                                  _mStaticActor(nullptr),
                                  _mDynamicActor(nullptr),
                                  _mWrappedWorld(world),
                                  _mWrappedBody(body) {
    _mImpl.ptr = 0;
    _mNode = node;
};

PhysXSharedBody *PhysXSharedBody::getSharedBody(const Node *node, PhysXWorld *const world, PhysXRigidBody *const body) {
    auto iter = sharedBodesMap.find(const_cast<Node *>(node));
    PhysXSharedBody *newSB;
    if (iter != sharedBodesMap.end()) {
        newSB = iter->second;
        CC_ASSERT_EQ(newSB->_mWrappedWorld, world);
    } else {
        newSB = ccnew PhysXSharedBody(const_cast<Node *>(node), world, body);
        newSB->_mFilterData.word0 = 1;
        newSB->_mFilterData.word1 = world->getMaskByIndex(0);
        sharedBodesMap.insert(std::pair<Node *, PhysXSharedBody *>(const_cast<Node *>(node), newSB));
    }
    if (body != nullptr) {
        const auto group = body->getInitialGroup();
        newSB->_mWrappedBody = body;
        newSB->_mFilterData.word0 = group;
        newSB->_mFilterData.word1 = group ? world->getMaskByIndex(std::countr_zero(group)) : 0;
        newSB->setCollisionFilter(newSB->_mFilterData);
    }
    return newSB;
}

void PhysXSharedBody::clearCache() {
    // Move the map to avoid erase operation in the following for loop since 'delete' will trigger ~PhysxSharedBody.
    // clearCache is invoked only in the destructor of PhysXWorld.
    auto tmpMap = std::move(sharedBodesMap);
    for (auto &e : tmpMap) {
        delete e.second;
    }
    sharedBodesMap.clear();
}

PhysXSharedBody::~PhysXSharedBody() {
    sharedBodesMap.erase(_mNode);
    if (_mStaticActor != nullptr) PX_RELEASE(_mStaticActor);
    if (_mDynamicActor != nullptr) PX_RELEASE(_mDynamicActor);
}

PhysXSharedBody::UActor PhysXSharedBody::getImpl() {
    initActor();
    _mImpl.ptr = isStatic() ? reinterpret_cast<uintptr_t>(_mStaticActor) : reinterpret_cast<uintptr_t>(_mDynamicActor);
    return _mImpl;
}

void PhysXSharedBody::setType(ERigidBodyType v) {
    if (_mType == v) return;
    if (v == ERigidBodyType::DYNAMIC &&
        std::any_of(_mWrappedShapes.begin(), _mWrappedShapes.end(), [](const auto *shape) {
            return requiresStaticOrKinematic(*shape);
        })) {
        CCLOGWARN("A plane, triangle mesh or heightfield can only have a static or kinematic rigid body.");
        return;
    }
    _mHasNodeTransform = false;
    _mType = v;
    initActor();
    if (isStatic()) {
        _mImpl.ptr = reinterpret_cast<uintptr_t>(_mStaticActor);
    } else {
        _mImpl.ptr = reinterpret_cast<uintptr_t>(_mDynamicActor);
        _mImpl.rigidDynamic->setRigidBodyFlag(physx::PxRigidBodyFlag::eKINEMATIC, _mType == ERigidBodyType::KINEMATIC);
    }
}

void PhysXSharedBody::unbindRigidBody(const PhysXRigidBody *body) {
    if (_mWrappedBody != body) return;
    _mWrappedBody = nullptr;
    if (!_mWrappedShapes.empty()) setType(ERigidBodyType::STATIC);
}

void PhysXSharedBody::reference(bool v) {
    v ? _mRef++ : _mRef--;
    if (_mRef == 0) delete this;
}

void PhysXSharedBody::enabled(bool v) {
    if (v) {
        if (_mIndex < 0) {
            _mIndex = 1;
            _mWrappedWorld->addActor(*this);
        }
    } else {
        const auto *body = _mWrappedBody;
        const bool isRemove = _mIndex >= 0 && _mWrappedShapes.empty() && (!body || !body->isEnabled());
        if (isRemove) {
            _mIndex = -1;
            if (!isStaticOrKinematic()) {
                clearVelocity();
            }
            _mWrappedWorld->removeActor(*this);
        }
    }
}

void PhysXSharedBody::initActor() {
    const bool temp = _mIsStatic;
    if (isStatic()) {
        _mIsStatic = true;
        initStaticActor();
    } else {
        _mIsStatic = false;
        initDynamicActor();
    }
    if (temp != _mIsStatic) switchActor(temp);
}

void PhysXSharedBody::switchActor(const bool isStaticBefore) {
    if (_mStaticActor == nullptr || _mDynamicActor == nullptr) return;
    if (isStaticBefore) _mDynamicActor->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, isKinematic());
    PxRigidActor &a0 = isStaticBefore ? *reinterpret_cast<PxRigidActor *>(_mStaticActor) : *reinterpret_cast<PxRigidActor *>(_mDynamicActor);
    PxRigidActor &a1 = !isStaticBefore ? *reinterpret_cast<PxRigidActor *>(_mStaticActor) : *reinterpret_cast<PxRigidActor *>(_mDynamicActor);
    a1.setGlobalPose(a0.getGlobalPose(), false);
    if (_mIndex >= 0) {
        _mWrappedWorld->getScene().removeActor(a0, false);
        _mWrappedWorld->getScene().addActor(a1);
    }
    for (auto const &ws : _mWrappedShapes) {
        a0.detachShape(ws->getShape(), false);
        a1.attachShape(ws->getShape());
    }
    for (auto *joint : _mWrappedJoints0) joint->reattachActor(PxJointActorIndex::eACTOR0, a1);
    for (auto *joint : _mWrappedJoints1) joint->reattachActor(PxJointActorIndex::eACTOR1, a1);
    if (isStaticBefore) {
        if (isDynamic()) {
            if (isInWorld()) _mDynamicActor->wakeUp();
            PxRigidBodyExt::setMassAndUpdateInertia(*_mDynamicActor, _mMass);
        }
    }
}

void PhysXSharedBody::initStaticActor() {
    if (_mStaticActor == nullptr) {
        PxPhysics &phy = PxGetPhysics();
        _mStaticActor = phy.createRigidStatic(initialPose(*getNode()));
    }
}

void PhysXSharedBody::initDynamicActor() {
    if (_mDynamicActor == nullptr) {
        PxPhysics &phy = PxGetPhysics();
        _mDynamicActor = phy.createRigidDynamic(initialPose(*getNode()));
        _mDynamicActor->setRigidBodyFlag(PxRigidBodyFlag::eKINEMATIC, isKinematic());
    }
}

void PhysXSharedBody::syncScale() {
    for (auto const &sb : _mWrappedShapes) {
        sb->updateScale();
    }

    for (auto const &sb : _mWrappedJoints0) {
        sb->updateScale0();
    }

    for (auto const &sb : _mWrappedJoints1) {
        sb->updateScale1();
    }
}

void PhysXSharedBody::syncSceneToPhysics() {
    const auto transform = host::readNodeTransform(*getNode());
    const auto pose = makePxPose(transform);
    if (!pose.isValid()) return;
    if (!_mHasNodeTransform || !host::samePosition(transform.scale, _mLastNodeTransform.scale)) {
        syncScale();
        _mLastNodeTransform.scale = transform.scale;
    }
    if (!_mHasNodeTransform || !host::samePosition(transform.position, _mLastNodeTransform.position) ||
        !host::sameRotation(transform.rotation, _mLastNodeTransform.rotation)) {
        if (isKinematic()) {
            getImpl().rigidDynamic->setKinematicTarget(pose);
        } else {
            getImpl().rigidActor->setGlobalPose(pose, true);
        }
        _mLastNodeTransform.position = transform.position;
        _mLastNodeTransform.rotation = transform.rotation;
    }
    _mHasNodeTransform = true;
}

void PhysXSharedBody::syncSceneWithCheck() {
    syncSceneToPhysics();
}

void PhysXSharedBody::syncPhysicsToScene() {
    if (isStaticOrKinematic()) return;
    const auto pose = _mDynamicActor->getGlobalPose();
    const Vec3 position{pose.p.x, pose.p.y, pose.p.z};
    const Quaternion rotation{pose.q.x, pose.q.y, pose.q.z, pose.q.w};
    if (host::writeNodeWorldPose(*getNode(), position, rotation)) {
        _mLastNodeTransform.position = host::nodeWorldPosition(*getNode());
        _mLastNodeTransform.rotation = host::nodeWorldRotation(*getNode());
    }
}

void PhysXSharedBody::syncPhysicsToScene(const ccstd::vector<PhysXSharedBody *> &bodies) {
    ccstd::vector<std::pair<size_t, PhysXSharedBody *>> ordered;
    ordered.reserve(bodies.size());
    for (auto *body : bodies) {
        if (body->isDynamic()) ordered.emplace_back(nodeDepth(*body->getNode()), body);
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &entry : ordered) entry.second->syncPhysicsToScene();
}

void PhysXSharedBody::addShape(const PhysXShape &shape) {
    auto beg = _mWrappedShapes.begin();
    auto end = _mWrappedShapes.end();
    auto iter = std::find(beg, end, &shape);
    if (iter == end) {
        shape.getShape().setSimulationFilterData(_mFilterData);
        shape.getShape().setQueryFilterData(_mFilterData);
        if (!getImpl().rigidActor->attachShape(shape.getShape())) return;
        _mWrappedShapes.push_back(&const_cast<PhysXShape &>(shape));
        if (!shape.isTrigger()) {
            if (isDynamic()) PxRigidBodyExt::setMassAndUpdateInertia(*getImpl().rigidDynamic, _mMass);
        }
    }
}

void PhysXSharedBody::removeShape(const PhysXShape &shape) {
    auto beg = _mWrappedShapes.begin();
    auto end = _mWrappedShapes.end();
    auto iter = std::find(beg, end, &shape);
    if (iter != end) {
        _mWrappedShapes.erase(iter);
        getImpl().rigidActor->detachShape(shape.getShape(), true);
        if (!const_cast<PhysXShape &>(shape).isTrigger()) {
            if (isDynamic()) PxRigidBodyExt::setMassAndUpdateInertia(*getImpl().rigidDynamic, _mMass);
        }
    }
}

void PhysXSharedBody::addJoint(const PhysXJoint &joint, const PxJointActorIndex::Enum index) {
    if (index == PxJointActorIndex::eACTOR1) {
        auto beg = _mWrappedJoints1.begin();
        auto end = _mWrappedJoints1.end();
        auto iter = std::find(beg, end, &joint);
        if (iter == end) _mWrappedJoints1.push_back(&const_cast<PhysXJoint &>(joint));
    } else {
        auto beg = _mWrappedJoints0.begin();
        auto end = _mWrappedJoints0.end();
        auto iter = std::find(beg, end, &joint);
        if (iter == end) _mWrappedJoints0.push_back(&const_cast<PhysXJoint &>(joint));
    }
}

void PhysXSharedBody::removeJoint(const PhysXJoint &joint, const PxJointActorIndex::Enum index) {
    if (index == PxJointActorIndex::eACTOR1) {
        auto beg = _mWrappedJoints1.begin();
        auto end = _mWrappedJoints1.end();
        auto iter = std::find(beg, end, &joint);
        if (iter != end) _mWrappedJoints1.erase(iter);
    } else {
        auto beg = _mWrappedJoints0.begin();
        auto end = _mWrappedJoints0.end();
        auto iter = std::find(beg, end, &joint);
        if (iter != end) _mWrappedJoints0.erase(iter);
    }
}

void PhysXSharedBody::setMass(float v) {
    if (v <= 0) v = 1e-7F;
    _mMass = v;
    if (isDynamic()) PxRigidBodyExt::setMassAndUpdateInertia(*getImpl().rigidDynamic, _mMass);
}

void PhysXSharedBody::setGroup(uint32_t v) {
    _mFilterData.word0 = v;
    setCollisionFilter(_mFilterData);
}

void PhysXSharedBody::setMask(uint32_t v) {
    _mFilterData.word1 = v;
    setCollisionFilter(_mFilterData);
}

void PhysXSharedBody::setCollisionFilter(const PxFilterData &data) {
    if (isDynamic() && isInWorld()) _mDynamicActor->wakeUp();
    for (auto const &ws : _mWrappedShapes) {
        ws->getShape().setQueryFilterData(data);
        ws->getShape().setSimulationFilterData(data);
    }
}

void PhysXSharedBody::clearForces() {
    if (!isInWorld()) return;
    if (isStaticOrKinematic()) return;
    _mDynamicActor->clearForce(PxForceMode::eFORCE);
    _mDynamicActor->clearForce(PxForceMode::eIMPULSE);
    _mDynamicActor->clearTorque(PxForceMode::eFORCE);
    _mDynamicActor->clearTorque(PxForceMode::eIMPULSE);
}

void PhysXSharedBody::clearVelocity() {
    if (isStaticOrKinematic()) return;
    _mDynamicActor->setLinearVelocity(PxVec3{PxIdentity}, false);
    _mDynamicActor->setAngularVelocity(PxVec3{PxIdentity}, false);
}

} // namespace physics
} // namespace cc
