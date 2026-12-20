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

#include "physics/physx/shapes/PhysXTrimesh.h"
#include "physics/host/NodeTransform.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"
#include "physics/physx/shapes/PhysXShape.h"

namespace cc {
namespace physics {

PhysXTrimesh::PhysXTrimesh() : _mMeshHandle(0),
                               _mConvex(false),
                               _mIsTrigger(false){};

void PhysXTrimesh::setMesh(uint32_t objectID) {
    const auto &world = PhysXWorld::getInstance();
    const auto handle = _mConvex
        ? reinterpret_cast<uintptr_t>(world.cookedResource<physx::PxConvexMesh>(objectID))
        : reinterpret_cast<uintptr_t>(world.cookedResource<physx::PxTriangleMesh>(objectID));
    if (!handle || _mMeshHandle == handle) return;
    if (_mShape) {
        getSharedBody().removeShape(*this);
        eraseFromShapeMap();
        _mShape->release();
        _mShape = nullptr;
    }
    _mMeshHandle = handle;
    if (_mSharedBody && _mMeshHandle) {
        onComponentSet();
        insertToShapeMap();
        if (_mEnabled) getSharedBody().addShape(*this);
        setAsTrigger(_mIsTrigger);
        updateCenter();
    }
}

void PhysXTrimesh::useConvex(bool v) {
    _mConvex = v;
}

void PhysXTrimesh::onComponentSet() {
    if (_mMeshHandle) {
        const auto &mat = getDefaultMaterial();
        if (_mConvex) {
            physx::PxConvexMeshGeometry geom;
            geom.convexMesh = reinterpret_cast<physx::PxConvexMesh *>(_mMeshHandle);
            // geom.meshFlags = PxConvexMeshGeometryFlags::eTIGHT_BOUNDS;
            _mShape = PxGetPhysics().createShape(geom, mat, true);
        } else {
            physx::PxTriangleMeshGeometry geom;
            geom.triangleMesh = reinterpret_cast<physx::PxTriangleMesh *>(_mMeshHandle);
            // geom.meshFlags = PxMeshGeometryFlag::eDOUBLE_SIDED;
            _mShape = PxGetPhysics().createShape(geom, mat, true);
        }
        updateGeometry();
    }
}

void PhysXTrimesh::updateScale() {
    updateGeometry();
    updateCenter();
}

void PhysXTrimesh::updateGeometry() {
    if (!_mShape) return;
    physx::PxVec3 scale;
    pxSetVec3Ext(scale, host::nodeWorldScale(*getSharedBody().getNode()));
    const auto &current = getShape().getGeometry();
    if (current.getType() == physx::PxGeometryType::eCONVEXMESH) {
        auto geometry = static_cast<const physx::PxConvexMeshGeometry &>(current);
        geometry.scale = physx::PxMeshScale{scale.abs()};
        if (geometry.isValid()) getShape().setGeometry(geometry);
    } else if (current.getType() == physx::PxGeometryType::eTRIANGLEMESH) {
        auto geometry = static_cast<const physx::PxTriangleMeshGeometry &>(current);
        geometry.scale = physx::PxMeshScale{scale};
        if (geometry.isValid()) getShape().setGeometry(geometry);
    }
}

void PhysXTrimesh::setAsTrigger(bool v) {
    _mIsTrigger = v;
    if (_mShape) {
        PhysXShape::setAsTrigger(v);
    }
}

} // namespace physics
} // namespace cc
