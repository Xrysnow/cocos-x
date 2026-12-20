/****************************************************************************
 Copyright (c) 2023 Xiamen Yaji Software Co., Ltd.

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

#include "physics/physx/character-controllers/PhysXCharacterController.h"
#include "physics/host/NodeTransform.h"
#include <cmath>
#include "base/std/container/unordered_map.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"
#include "physics/physx/shapes/PhysXShape.h"

namespace cc {
namespace physics {

//PxShape --> PhysXShape
void ControllerHitReport::onShapeHit(const physx::PxControllerShapeHit& hit) {
    const auto& hitShape = getPxShapeMap().find(reinterpret_cast<uintptr_t>(hit.shape));
    if (hitShape == getPxShapeMap().end()) return;
    uint32_t shapeObjectID = hitShape->second;

    const auto& cct = getPxCCTMap().find(reinterpret_cast<uintptr_t>(hit.controller));
    if (cct == getPxCCTMap().end()) return;
    uint32_t cctObjectID = cct->second;

    CharacterControllerContact contact;
    contact.worldPosition = cc::Vec3(static_cast<float>(hit.worldPos.x),
                                    static_cast<float>(hit.worldPos.y),
                                    static_cast<float>(hit.worldPos.z));
    contact.worldNormal = cc::Vec3(hit.worldNormal.x, hit.worldNormal.y, hit.worldNormal.z);
    contact.motionDirection = cc::Vec3(hit.dir.x, hit.dir.y, hit.dir.z);
    contact.motionLength = hit.length;

    std::shared_ptr<CCTShapeEventPair> pair = std::make_shared<CCTShapeEventPair>(cctObjectID, shapeObjectID);
    pair->contacts.push_back(contact);

    auto& pairs = PhysXWorld::getInstance().getCCTShapeEventPairs();
    pairs.push_back(pair);
}

void ControllerHitReport::onControllerHit(const physx::PxControllersHit& hit) {
}

void ControllerHitReport::onObstacleHit(const physx::PxControllerObstacleHit& hit) {
}

physx::PxQueryHitType::Enum QueryFilterCallback::preFilter(const physx::PxFilterData& filterData,
                                                           const physx::PxShape* shape, const physx::PxRigidActor*, physx::PxHitFlags&) {
    if (shape->getFlags().isSet(physx::PxShapeFlag::eTRIGGER_SHAPE)) return physx::PxQueryHitType::eNONE;
    //PxShape --> PhysXShape ID
    const auto& hitShape = getPxShapeMap().find(reinterpret_cast<uintptr_t>(shape));
    if (hitShape == getPxShapeMap().end()) {
        return physx::PxQueryHitType::eNONE;
    }
    //PhysXShape ID --> PhysXShape pointer
    uintptr_t wrapperPtrShape = PhysXWorld::getInstance().getWrapperPtrWithObjectID(hitShape->second);
    if (wrapperPtrShape == 0) {
        return physx::PxQueryHitType::eNONE;
    }
    PhysXShape* wrapperShape = reinterpret_cast<PhysXShape*>(wrapperPtrShape);
    if (!(filterData.word0 & wrapperShape->getMask()) || !(filterData.word1 & wrapperShape->getGroup())) {
        return physx::PxQueryHitType::eNONE;
    }
    return physx::PxQueryHitType::eBLOCK;
}

physx::PxQueryHitType::Enum QueryFilterCallback::postFilter(const physx::PxFilterData&, const physx::PxQueryHit&,
                                                           const physx::PxShape*, const physx::PxRigidActor*) {
    return physx::PxQueryHitType::eNONE;
}

PhysXCharacterController::PhysXCharacterController() {
    _mObjectID = PhysXWorld::getInstance().addWrapperObject(reinterpret_cast<uintptr_t>(this));
    _mFilterData = physx::PxFilterData(1, 1, 1, 0);
};

void PhysXCharacterController::release() {
    eraseFromCCTMap();
    if (_impl) {
        _impl->release();
        _impl = nullptr;
    }
}

bool PhysXCharacterController::initialize(Node* node) {
    _mNode = node;
    onComponentSet();

    if (_impl == nullptr) {
        return false;
    } else {
        PhysXWorld::getInstance().addCCT(*this);
        return true;
    }
}

void PhysXCharacterController::onEnable() {
    _mEnabled = true;
    _mHasNodeTransform = false;
}

void PhysXCharacterController::onDisable() {
    _mEnabled = false;
}

void PhysXCharacterController::onDestroy() {
    release();
    PhysXWorld::getInstance().removeCCT(*this);
    PhysXWorld::getInstance().removeWrapperObject(_mObjectID);
}

cc::Vec3 PhysXCharacterController::getPosition() {
    if (!_impl) return Vec3::ZERO;
    const auto &pos = _impl->getPosition();
    return Vec3{static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z)};
}

void PhysXCharacterController::setPosition(float x, float y, float z) {
    if (_impl && _impl->setPosition(physx::PxExtendedVec3{x, y, z})) syncPhysicsToScene();
}

bool PhysXCharacterController::onGround() {
    return (_pxCollisionFlags & physx::PxControllerCollisionFlag::Enum::eCOLLISION_DOWN);
}

void PhysXCharacterController::syncSceneToPhysics() {
    if (!_impl || !_mEnabled) return;
    const auto transform = host::readNodeTransform(*_mNode);
    const auto center = host::multiplyComponents(transform.scale, _mCenter);
    const auto position = transform.position + center;
    if (!physx::PxVec3{position.x, position.y, position.z}.isFinite()) return;
    if (!_mHasNodeTransform || !host::samePosition(_mLastScale, transform.scale)) syncScale();
    if (!_mHasNodeTransform || !host::samePosition(_mLastNodePosition, transform.position) ||
        !host::samePosition(_mLastCenter, center)) {
        _impl->setPosition(physx::PxExtendedVec3{position.x, position.y, position.z});
    }
    _mLastScale = transform.scale;
    _mLastNodePosition = transform.position;
    _mLastCenter = center;
    _mHasNodeTransform = true;
}

void PhysXCharacterController::syncScale() {
    updateScale();
}

//move
void PhysXCharacterController::move(float x, float y, float z, float minDist, float elapsedTime) {
    if (!_mEnabled || !_impl) return;
    syncSceneToPhysics();
    physx::PxVec3 disp{x, y, z};
    controllerFilter.mFilterData = &_mFilterData;
    controllerFilter.mFilterCallback = &_mFilterCallback;
    PhysXWorld::getInstance().getControllerManager().setOverlapRecoveryModule(_mOverlapRecovery);
    _pxCollisionFlags = _impl->move(disp, minDist, elapsedTime, controllerFilter);
    syncPhysicsToScene();
}

void PhysXCharacterController::setStepOffset(float v) {
    _mStepOffset = v;
    if (_impl) _impl->setStepOffset(v);
}

float PhysXCharacterController::getStepOffset() {
    return _mStepOffset;
}

void PhysXCharacterController::setSlopeLimit(float v) {
    _mSlopeLimit = v;
    if (_impl) _impl->setSlopeLimit(std::cos(CC_DEGREES_TO_RADIANS(_mSlopeLimit)));
}

float PhysXCharacterController::getSlopeLimit() {
    return _mSlopeLimit;
}

void PhysXCharacterController::setContactOffset(float v) {
    _mContactOffset = v;
    if (_impl) _impl->setContactOffset(v);
}

float PhysXCharacterController::getContactOffset() {
    return _mContactOffset;
}

void PhysXCharacterController::setDetectCollisions(bool v) {
    if (auto *shape = getShape()) shape->setFlag(physx::PxShapeFlag::eSIMULATION_SHAPE, v);
}

void PhysXCharacterController::setOverlapRecovery(bool v) {
    _mOverlapRecovery = v;
}

void PhysXCharacterController::setCenter(float x, float y, float z) {
    _mCenter = Vec3(x, y, z);
}

uint32_t PhysXCharacterController::getGroup() {
    return _mFilterData.word0;
}

void PhysXCharacterController::setGroup(uint32_t g) {
    _mFilterData.word0 = g;
    updateFilterData();
}

uint32_t PhysXCharacterController::getMask() {
    return _mFilterData.word1;
}

void PhysXCharacterController::setMask(uint32_t m) {
    _mFilterData.word1 = m;
    updateFilterData();
}

void PhysXCharacterController::updateEventListener(EShapeFilterFlag flag) {
    _mFilterData.word3 |= physx::PxU32(flag);
    updateFilterData();
}

void PhysXCharacterController::updateFilterData() {
    setSimulationFilterData(_mFilterData);
}

void PhysXCharacterController::setSimulationFilterData(physx::PxFilterData filterData) {
    if (auto *shape = getShape()) shape->setSimulationFilterData(filterData);
}

void PhysXCharacterController::syncPhysicsToScene() {
    if (!_impl || !_mEnabled) return;
    if (host::writeNodeWorldPosition(*_mNode, getPosition() - scaledCenter())) {
        _mLastNodePosition = host::nodeWorldPosition(*_mNode);
    }
}

void PhysXCharacterController::insertToCCTMap() {
    if (_impl) {
        getPxCCTMap().insert(std::pair<uintptr_t, uint32_t>(reinterpret_cast<uintptr_t>(_impl), getObjectID()));
        getPxCCTMap().insert(std::pair<uintptr_t, uint32_t>(reinterpret_cast<uintptr_t>(getShape()), getObjectID()));
    }
}

void PhysXCharacterController::eraseFromCCTMap() {
    if (_impl) {
        getPxCCTMap().erase(reinterpret_cast<uintptr_t>(_impl));
        getPxCCTMap().erase(reinterpret_cast<uintptr_t>(getShape()));
    }
}

cc::Vec3 PhysXCharacterController::scaledCenter() {
    return host::multiplyComponents(host::nodeWorldScale(*_mNode), _mCenter);
}

physx::PxShape* PhysXCharacterController::getShape() {
    if (_impl) {
        //cct's shape
        physx::PxRigidDynamic* actor = _impl->getActor();
        physx::PxShape* shape = nullptr;
        actor->getShapes(&shape, 1);
        return shape;
    }
    return nullptr;
}
} // namespace physics
} // namespace cc
