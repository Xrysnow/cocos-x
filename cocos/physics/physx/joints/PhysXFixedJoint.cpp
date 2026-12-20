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

#include "physics/physx/joints/PhysXFixedJoint.h"
#include "physics/host/NodeTransform.h"
#include "math/Quaternion.h"
#include "physics/physx/PhysXSharedBody.h"
#include "physics/physx/PhysXUtils.h"

namespace cc {
namespace physics {

void PhysXFixedJoint::onComponentSet() {
    _transA = physx::PxTransform(physx::PxIdentity);
    _transB = physx::PxTransform(physx::PxIdentity);

    _mJoint = PxFixedJointCreate(PxGetPhysics(), &getTempRigidActor(), _transA, nullptr, _transB);

    updatePose();
    setEnableDebugVisualization(true);
}

void PhysXFixedJoint::setBreakForce(float force) {
    _breakForce = force;
    _mJoint->setBreakForce(_breakForce, _breakTorque);
}

void PhysXFixedJoint::setBreakTorque(float torque) {
    _breakTorque = torque;
    _mJoint->setBreakForce(_breakForce, _breakTorque);
}

void PhysXFixedJoint::updateScale0() {
    updatePose();
}

void PhysXFixedJoint::updateScale1() {
    updatePose();
}

void PhysXFixedJoint::updatePose() {
    _transA = physx::PxTransform(physx::PxIdentity);
    _transB = physx::PxTransform(physx::PxIdentity);

    pxSetVec3Ext(_transA.p, host::nodeWorldPosition(*_mSharedBody->getNode()));
    pxSetQuatExt(_transA.q, host::nodeWorldRotation(*_mSharedBody->getNode()));
    if (_mConnectedBody) {
        pxSetVec3Ext(_transB.p, host::nodeWorldPosition(*_mConnectedBody->getNode()));
        pxSetQuatExt(_transB.q, host::nodeWorldRotation(*_mConnectedBody->getNode()));
    }
    _mJoint->setLocalPose(physx::PxJointActorIndex::eACTOR0, _transA.getInverse());
    _mJoint->setLocalPose(physx::PxJointActorIndex::eACTOR1, _transB.getInverse());
}

} // namespace physics
} // namespace cc
