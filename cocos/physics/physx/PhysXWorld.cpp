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

#include "physics/physx/PhysXWorld.h"
#include "base/memory/Memory.h"
#include <stdexcept>
#include "physics/physx/PhysXFilterShader.h"
#include "physics/physx/PhysXInc.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/joints/PhysXJoint.h"
#include "physics/spec/IWorld.h"
#if CC_USE_GEOMETRY_RENDERER
#include "core/Root.h"
#include "renderer/pipeline/Define.h"
#include "renderer/pipeline/RenderPipeline.h"
#include "scene/Camera.h"
#include "scene/RenderWindow.h"
#endif

namespace cc {
namespace physics {

PhysXWorld *PhysXWorld::instance = nullptr;
uint32_t PhysXWorld::_msWrapperObjectID = 1; // starts from 1 because 0 means null
uint32_t PhysXWorld::_msPXObjectID = 1; // 0 is an invalid cooking result

PhysXWorld &PhysXWorld::getInstance() {
    return *instance;
}

physx::PxFoundation &PhysXWorld::getFundation() {
    return *getInstance()._mFoundation;
}

physx::PxPhysics &PhysXWorld::getPhysics() {
    return *getInstance()._mPhysics;
}

physx::PxControllerManager &PhysXWorld::getControllerManager() {
    return *getInstance()._mControllerManager;
}

PhysXWorld::PhysXWorld() {
    if (instance) throw std::logic_error("Only one active physics world is supported");
    static physx::PxDefaultAllocator gAllocator;
    static physx::PxDefaultErrorCallback gErrorCallback;
    try {
        _mFoundation = PxCreateFoundation(PX_PHYSICS_VERSION, gAllocator, gErrorCallback);
        if (!_mFoundation) throw std::runtime_error("PxCreateFoundation failed");
        _mPhysics = PxCreatePhysics(PX_PHYSICS_VERSION, *_mFoundation, physx::PxTolerancesScale{});
        if (!_mPhysics) throw std::runtime_error("PxCreatePhysics failed");
        _extensionsInitialized = PxInitExtensions(*_mPhysics, nullptr);
        if (!_extensionsInitialized) throw std::runtime_error("PxInitExtensions failed");
        _mDispatcher = physx::PxDefaultCpuDispatcherCreate(0);
        if (!_mDispatcher) throw std::runtime_error("PxDefaultCpuDispatcherCreate failed");
        _mEventMgr = new PhysXEventManager();

        physx::PxSceneDesc sceneDesc(_mPhysics->getTolerancesScale());
        sceneDesc.gravity = physx::PxVec3(0.0F, -10.0F, 0.0F);
        sceneDesc.cpuDispatcher = _mDispatcher;
        sceneDesc.kineKineFilteringMode = physx::PxPairFilteringMode::eKEEP;
        sceneDesc.staticKineFilteringMode = physx::PxPairFilteringMode::eKEEP;
        sceneDesc.flags |= physx::PxSceneFlag::eENABLE_CCD;
        sceneDesc.filterShader = simpleFilterShader;
        sceneDesc.simulationEventCallback = &_mEventMgr->getEventCallback();
        _mScene = _mPhysics->createScene(sceneDesc);
        if (!_mScene) throw std::runtime_error("PhysX scene creation failed");
        _mControllerManager = PxCreateControllerManager(*_mScene);
        if (!_mControllerManager) throw std::runtime_error("PxCreateControllerManager failed");
        _mCollisionMatrix[0] = 1;
        if (!createMaterial(0, 0.6F, 0.6F, 0.1F, 2, 2)) throw std::runtime_error("PhysX default material creation failed");
        instance = this;
    } catch (...) {
        releaseResources();
        throw;
    }
}

PhysXWorld::~PhysXWorld() {
    PhysXSharedBody::clearCache();
    PhysXJoint::releaseTempRigidActor();
    releaseResources();
    instance = nullptr;
}

void PhysXWorld::releaseResources() {
    PX_RELEASE(_mControllerManager);
    PX_RELEASE(_mScene);
    delete _mEventMgr;
    getPxShapeMap().clear();
    getPxCCTMap().clear();
    for (const auto &entry : getPxMaterialMap()) {
        reinterpret_cast<physx::PxMaterial *>(entry.second)->release();
    }
    getPxMaterialMap().clear();
    // Cooking returns one reference owned by this World, independently of shapes.
    for (const auto &entry : _mPXObjects) entry.second->release();
    _mPXObjects.clear();
    PX_RELEASE(_mDispatcher);
    if (_extensionsInitialized) PxCloseExtensions();
    PX_RELEASE(_mPhysics);
    PX_RELEASE(_mFoundation);
}

void PhysXWorld::step(float fixedTimeStep) {
    if (!std::isfinite(fixedTimeStep) || fixedTimeStep <= 0.0F) return;
    if (!_mScene->simulate(fixedTimeStep) || !_mScene->fetchResults(true)) return;
    syncPhysicsToScene();
#if CC_USE_GEOMETRY_RENDERER
    debugDraw();
#endif
}

#if CC_USE_GEOMETRY_RENDERER
pipeline::GeometryRenderer *PhysXWorld::getDebugRenderer() {
    auto cameras = Root::getInstance()->getMainWindow()->getCameras();
    scene::Camera *camera = nullptr;
    for (int c = 0; c < cameras.size(); c++) {
        if (!cameras[c])
            continue;
        const bool defaultCamera = cameras[c]->getVisibility() & static_cast<uint32_t>(pipeline::LayerList::DEFAULT);
        if (defaultCamera) {
            camera = cameras[c];
            break;
        }
    }

    if (camera) {
        camera->initGeometryRenderer();
        return camera->getGeometryRenderer();
    }

    return nullptr;
}

void PhysXWorld::debugDraw() {
    pipeline::GeometryRenderer *debugRenderer = getDebugRenderer();
    if (!debugRenderer) return;
    _debugLineCount = 0;
    static Vec3 v0, v1;
    static gfx::Color c;
    auto &rb = _mScene->getRenderBuffer();
    // lines
    for (int i = 0; i < rb.getNbLines(); i++) {
        if (_debugLineCount < _MAX_DEBUG_LINE_COUNT) {
            _debugLineCount++;
            const physx::PxDebugLine &line = rb.getLines()[i];
            pxSetColor(c, line.color0);
            pxSetVec3Ext(v0, line.pos0);
            pxSetVec3Ext(v1, line.pos1);
            debugRenderer->addLine(v0, v1, c);
        }
    }
    // triangles
    for (int i = 0; i < rb.getNbTriangles(); i++) {
        if (_debugLineCount < _MAX_DEBUG_LINE_COUNT - 3) {
            _debugLineCount = _debugLineCount + 3;
            const physx::PxDebugTriangle &triangle = rb.getTriangles()[i];
            pxSetColor(c, triangle.color0);
            pxSetVec3Ext(v0, triangle.pos0);
            pxSetVec3Ext(v1, triangle.pos1);
            debugRenderer->addLine(v0, v1, c);
            pxSetVec3Ext(v0, triangle.pos1);
            pxSetVec3Ext(v1, triangle.pos2);
            debugRenderer->addLine(v0, v1, c);
            pxSetVec3Ext(v0, triangle.pos2);
            pxSetVec3Ext(v1, triangle.pos0);
            debugRenderer->addLine(v0, v1, c);
        }
    }
}

void PhysXWorld::setDebugDrawMode() {
    if (uint32_t(_debugDrawFlags) & uint32_t(EPhysicsDrawFlags::WIRE_FRAME)) {
        _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eCOLLISION_SHAPES, 1);
    } else {
        _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eCOLLISION_SHAPES, 0);
    }

    bool drawConstraint = bool(uint32_t(_debugDrawFlags) & uint32_t(EPhysicsDrawFlags::CONSTRAINT));
    float internalConstraintSize = drawConstraint ? _debugConstraintSize : 0;
    _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eJOINT_LOCAL_FRAMES, internalConstraintSize);
    _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eJOINT_LIMITS, internalConstraintSize);

    if (uint32_t(_debugDrawFlags) & uint32_t(EPhysicsDrawFlags::AABB)) {
        _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eCOLLISION_AABBS, 1);
    } else {
        _mScene->setVisualizationParameter(physx::PxVisualizationParameter::eCOLLISION_AABBS, 0);
    }
}

void PhysXWorld::setDebugDrawFlags(EPhysicsDrawFlags flags) {
    _debugDrawFlags = flags;
    setDebugDrawMode();
}

EPhysicsDrawFlags PhysXWorld::getDebugDrawFlags() {
    return _debugDrawFlags;
}

void PhysXWorld::setDebugDrawConstraintSize(float size) {
    _debugConstraintSize = size;
    setDebugDrawMode();
}

float PhysXWorld::getDebugDrawConstraintSize() {
    return _debugConstraintSize;
}
#endif

void PhysXWorld::setGravity(float x, float y, float z) {
    _mScene->setGravity(physx::PxVec3(x, y, z));
}

void PhysXWorld::destroy() {
}

void PhysXWorld::setCollisionMatrix(uint32_t index, uint32_t mask) {
    if (index > 31) return;
    _mCollisionMatrix[index] = mask;
}

uint32_t PhysXWorld::createConvex(ConvexDesc &desc) {
    if (!desc.positions || desc.positionLength < 4) return 0;
    physx::PxConvexMeshDesc convexDesc;
    convexDesc.points.count = desc.positionLength;
    convexDesc.points.stride = sizeof(physx::PxVec3);
    convexDesc.points.data = static_cast<physx::PxVec3 *>(desc.positions);
    convexDesc.flags = physx::PxConvexFlag::eCOMPUTE_CONVEX;
    physx::PxConvexMesh *convexMesh = PxCreateConvexMesh(
        physx::PxCookingParams(_mPhysics->getTolerancesScale()), convexDesc, _mPhysics->getPhysicsInsertionCallback());
    return addPXObject(convexMesh);
}

uint32_t PhysXWorld::createTrimesh(TrimeshDesc &desc) {
    if (!desc.positions || desc.positionLength < 3 || !desc.triangles || !desc.triangleLength ||
        desc.triangleLength > UINT32_MAX / 3) return 0;
    for (uint32_t i = 0; i < 3 * desc.triangleLength; ++i) {
        const auto index = desc.isU16 ? static_cast<const uint16_t *>(desc.triangles)[i]
                                      : static_cast<const uint32_t *>(desc.triangles)[i];
        if (index >= desc.positionLength) return 0;
    }
    physx::PxTriangleMeshDesc meshDesc;
    meshDesc.points.count = desc.positionLength;
    meshDesc.points.stride = sizeof(physx::PxVec3);
    meshDesc.points.data = static_cast<physx::PxVec3 *>(desc.positions);
    meshDesc.triangles.count = desc.triangleLength;
    if (desc.isU16) {
        meshDesc.triangles.stride = 3 * sizeof(physx::PxU16);
        meshDesc.triangles.data = static_cast<physx::PxU16 *>(desc.triangles);
        meshDesc.flags = physx::PxMeshFlag::e16_BIT_INDICES;
    } else {
        meshDesc.triangles.stride = 3 * sizeof(physx::PxU32);
        meshDesc.triangles.data = static_cast<physx::PxU32 *>(desc.triangles);
    }
    physx::PxTriangleMesh *triangleMesh = PxCreateTriangleMesh(
        physx::PxCookingParams(_mPhysics->getTolerancesScale()), meshDesc, _mPhysics->getPhysicsInsertionCallback());
    return addPXObject(triangleMesh);
}

uint32_t PhysXWorld::createHeightField(HeightFieldDesc &desc) {
    const auto rows = desc.rows;
    const auto columns = desc.columns;
    if (!desc.samples || rows < 2 || columns < 2 || rows > UINT32_MAX / columns) return 0;
    ccstd::vector<physx::PxHeightFieldSample> samples(rows * columns);
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i].height = static_cast<const int16_t *>(desc.samples)[i];
        samples[i].materialIndex0 = 0;
        samples[i].materialIndex1 = 0;
    }
    physx::PxHeightFieldDesc hfDesc;
    hfDesc.nbRows = rows;
    hfDesc.nbColumns = columns;
    hfDesc.samples.data = samples.data();
    hfDesc.samples.stride = sizeof(physx::PxHeightFieldSample);
    physx::PxHeightField *hf = PxCreateHeightField(hfDesc, _mPhysics->getPhysicsInsertionCallback());
    return addPXObject(hf);
}

bool PhysXWorld::createMaterial(uint16_t id, float f, float df, float r,
                                uint8_t m0, uint8_t m1) {
    physx::PxMaterial *mat;
    auto &m = getPxMaterialMap();
    if (m.find(id) == m.end()) {
        mat = _mPhysics->createMaterial(f, df, r);
        if (!mat) return false;
        m[id] = reinterpret_cast<uintptr_t>(mat);
        mat->setFrictionCombineMode(physx::PxCombineMode::Enum(m0));
        mat->setRestitutionCombineMode(physx::PxCombineMode::Enum(m1));
    } else {
        mat = reinterpret_cast<physx::PxMaterial *>(m[id]);
        mat->setStaticFriction(f);
        mat->setDynamicFriction(df);
        mat->setRestitution(r);
        mat->setFrictionCombineMode(physx::PxCombineMode::Enum(m0));
        mat->setRestitutionCombineMode(physx::PxCombineMode::Enum(m1));
    }
    return true;
}

uintptr_t PhysXWorld::getPXMaterialPtrWithMaterialID(uint32_t materialID) {
    auto &m = getPxMaterialMap();
    auto const &it = m.find(materialID);
    if (it == m.end()) {
        return 0;
    } else {
        return it->second;
    }
}

void PhysXWorld::emitEvents() {
    _mEventMgr->refreshPairs();
}

void PhysXWorld::syncSceneToPhysics() {
    for (auto const &sb : _mSharedBodies) {
        sb->syncSceneToPhysics();
    }
    for (auto const &cct : _mCCTs) {
        cct->syncSceneToPhysics();
    }
}

uint32_t PhysXWorld::getMaskByIndex(uint32_t i) {
    if (i > 31) i = 0;
    return _mCollisionMatrix[i];
}

void PhysXWorld::syncPhysicsToScene() {
    PhysXSharedBody::syncPhysicsToScene(_mSharedBodies);
}

void PhysXWorld::syncSceneWithCheck() {
    for (auto const &sb : _mSharedBodies) {
        sb->syncSceneWithCheck();
    }
}

void PhysXWorld::setAllowSleep(bool val) {
}

void PhysXWorld::addActor(const PhysXSharedBody &sb) {
    auto beg = _mSharedBodies.begin();
    auto end = _mSharedBodies.end();
    auto iter = std::find(beg, end, &sb);
    if (iter == end) {
        _mScene->addActor(*(const_cast<PhysXSharedBody &>(sb).getImpl().rigidActor));
        _mSharedBodies.push_back(&const_cast<PhysXSharedBody &>(sb));
    }
}

void PhysXWorld::removeActor(const PhysXSharedBody &sb) {
    auto beg = _mSharedBodies.begin();
    auto end = _mSharedBodies.end();
    auto iter = std::find(beg, end, &sb);
    if (iter != end) {
        _mScene->removeActor(*(const_cast<PhysXSharedBody &>(sb).getImpl().rigidActor), true);
        _mSharedBodies.erase(iter);
    }
}

void PhysXWorld::addCCT(const PhysXCharacterController &cct) {
    auto beg = _mCCTs.begin();
    auto end = _mCCTs.end();
    auto iter = std::find(beg, end, &cct);
    if (iter == end) {
        _mCCTs.push_back(&const_cast<PhysXCharacterController &>(cct));
    }
}

void PhysXWorld::removeCCT(const PhysXCharacterController &cct) {
    auto beg = _mCCTs.begin();
    auto end = _mCCTs.end();
    auto iter = std::find(beg, end, &cct);
    if (iter != end) {
        _mCCTs.erase(iter);
    }
}

namespace {
bool validQuery(const physx::PxVec3 &origin, physx::PxVec3 &direction, const RaycastOptions &options) {
    if (!origin.isFinite() || !direction.isFinite() || !options.mask ||
        !std::isfinite(options.distance) || options.distance <= 0.0F) return false;
    const float length = direction.normalize();
    return std::isfinite(length) && length > 0.0F;
}

// PxSceneQueryExt may return a full buffer of touches without reporting -1.
// Only publish a complete result, even when the previous query found more hits.
template <class Hit, class Query>
bool collectHits(ccstd::vector<Hit> &buffer, ccstd::vector<RaycastResult> &results, Query query) {
    physx::PxI32 count;
    for (;;) {
        count = query(buffer.data(), static_cast<physx::PxU32>(buffer.size()));
        if (count >= 0 && static_cast<size_t>(count) < buffer.size()) break;
        if (buffer.size() > static_cast<size_t>(INT32_MAX) / 2)
            throw std::length_error("PhysX hit count exceeds the query API limit");
        buffer.resize(buffer.size() * 2);
    }
    results.reserve(count);
    const auto &ids = getPxShapeMap();
    for (physx::PxI32 i = 0; i < count; ++i) {
        const auto &hit = buffer[i];
        const auto it = ids.find(reinterpret_cast<uintptr_t>(hit.shape));
        if (it == ids.end()) {
            results.clear();
            return false;
        }
        auto &result = results.emplace_back();
        result.shape = it->second;
        result.distance = hit.distance;
        pxSetVec3Ext(result.hitNormal, hit.normal);
        pxSetVec3Ext(result.hitPoint, hit.position);
    }
    return !results.empty();
}
} // namespace

bool PhysXWorld::raycast(RaycastOptions &opt) {
    physx::PxQueryCache *cache = nullptr;
    const auto o = opt.origin;
    const auto ud = opt.unitDir;
    physx::PxVec3 origin{o.x, o.y, o.z};
    physx::PxVec3 unitDir{ud.x, ud.y, ud.z};
    _raycastHits.clear();
    if (!validQuery(origin, unitDir, opt)) return false;
    physx::PxHitFlags flags = physx::PxHitFlag::ePOSITION | physx::PxHitFlag::eNORMAL;
    physx::PxSceneQueryFilterData filterData;
    filterData.data.word0 = opt.mask;
    filterData.data.word3 = QUERY_FILTER | (opt.queryTrigger ? 0 : QUERY_CHECK_TRIGGER);
    filterData.flags = physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER;
    return collectHits(getPxRaycastHitBuffer(), _raycastHits, [&](auto *data, physx::PxU32 capacity) {
        bool blockingHit = false;
        return physx::PxSceneQueryExt::raycastMultiple(
            getScene(), origin, unitDir, opt.distance, flags, data, capacity,
            blockingHit, filterData, &getQueryFilterShader(), cache);
    });
}

ccstd::vector<RaycastResult> &PhysXWorld::raycastResult() {
    return _raycastHits;
}

bool PhysXWorld::raycastClosest(RaycastOptions &opt) {
    _raycastClosest = {};
    physx::PxRaycastHit hit;
    physx::PxQueryCache *cache = nullptr;
    const auto o = opt.origin;
    const auto ud = opt.unitDir;
    physx::PxVec3 origin{o.x, o.y, o.z};
    physx::PxVec3 unitDir{ud.x, ud.y, ud.z};
    if (!validQuery(origin, unitDir, opt)) return false;
    physx::PxHitFlags flags = physx::PxHitFlag::ePOSITION | physx::PxHitFlag::eNORMAL;
    physx::PxSceneQueryFilterData filterData;
    filterData.data.word0 = opt.mask;
    filterData.data.word3 = QUERY_FILTER | (opt.queryTrigger ? 0 : QUERY_CHECK_TRIGGER) | QUERY_SINGLE_HIT;
    filterData.flags = physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER;
    const auto result = physx::PxSceneQueryExt::raycastSingle(
        getScene(), origin, unitDir, opt.distance, flags,
        hit, filterData, &getQueryFilterShader(), cache);
    if (result) {
        auto &r = raycastClosestResult();
        const auto &shapeIter = getPxShapeMap().find(reinterpret_cast<uintptr_t>(hit.shape));
        if (shapeIter == getPxShapeMap().end()) return false;
        r.shape = shapeIter->second;
        r.distance = hit.distance;
        pxSetVec3Ext(r.hitPoint, hit.position);
        pxSetVec3Ext(r.hitNormal, hit.normal);
    }
    return result;
}

RaycastResult &PhysXWorld::raycastClosestResult() {
    return _raycastClosest;
}

bool PhysXWorld::sweepBox(RaycastOptions &opt, float halfExtentX, float halfExtentY, float halfExtentZ,
                          float orientationW, float orientationX, float orientationY, float orientationZ) {
    return sweep(opt, physx::PxBoxGeometry{halfExtentX, halfExtentY, halfExtentZ},
                 physx::PxQuat(orientationX, orientationY, orientationZ, orientationW));
}

bool PhysXWorld::sweepBoxClosest(RaycastOptions &opt, float halfExtentX, float halfExtentY, float halfExtentZ,
                                 float orientationW, float orientationX, float orientationY, float orientationZ) {
    return sweepClosest(opt, physx::PxBoxGeometry{halfExtentX, halfExtentY, halfExtentZ},
                        physx::PxQuat(orientationX, orientationY, orientationZ, orientationW));
}

bool PhysXWorld::sweepSphere(RaycastOptions &opt, float radius) {
    return sweep(opt, physx::PxSphereGeometry{radius}, physx::PxQuat(0, 0, 0, 1));
}

bool PhysXWorld::sweepSphereClosest(RaycastOptions &opt, float radius) {
    return sweepClosest(opt, physx::PxSphereGeometry{radius}, physx::PxQuat(0, 0, 0, 1));
}

bool PhysXWorld::sweepCapsule(RaycastOptions &opt, float radius, float height,
                              float orientationW, float orientationX, float orientationY, float orientationZ) {
    //add an extra 90 degree rotation to PxCapsuleGeometry whose axis is originally along the X axis
    physx::PxQuat finalOrientation = physx::PxQuat(physx::PxPiDivTwo, physx::PxVec3{0.F, 0.F, 1.F});
    finalOrientation = physx::PxQuat(orientationX, orientationY, orientationZ, orientationW) * finalOrientation;
    return sweep(opt, physx::PxCapsuleGeometry{radius, height / 2.f}, finalOrientation);
}

bool PhysXWorld::sweepCapsuleClosest(RaycastOptions &opt, float radius, float height,
                                     float orientationW, float orientationX, float orientationY, float orientationZ) {
    //add an extra 90 degree rotation to PxCapsuleGeometry whose axis is originally along the X axis
    physx::PxQuat finalOrientation = physx::PxQuat(physx::PxPiDivTwo, physx::PxVec3{0.F, 0.F, 1.F});
    finalOrientation = physx::PxQuat(orientationX, orientationY, orientationZ, orientationW) * finalOrientation;
    return sweepClosest(opt, physx::PxCapsuleGeometry{radius, height / 2.f}, finalOrientation);
}

bool PhysXWorld::sweep(RaycastOptions &opt, const physx::PxGeometry &geometry, const physx::PxQuat &orientation) {
    physx::PxQueryCache *cache = nullptr;
    const auto o = opt.origin;
    const auto ud = opt.unitDir;
    physx::PxVec3 origin{o.x, o.y, o.z};
    physx::PxVec3 unitDir{ud.x, ud.y, ud.z};
    _sweepHits.clear();
    if (!validQuery(origin, unitDir, opt)) return false;
    physx::PxTransform pose{origin, orientation};
    physx::PxHitFlags flags = physx::PxHitFlag::ePOSITION | physx::PxHitFlag::eNORMAL;
    physx::PxSceneQueryFilterData filterData;
    filterData.data.word0 = opt.mask;
    filterData.data.word3 = QUERY_FILTER | (opt.queryTrigger ? 0 : QUERY_CHECK_TRIGGER);
    filterData.flags = physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER;
    return collectHits(getPxSweepHitBuffer(), _sweepHits, [&](auto *data, physx::PxU32 capacity) {
        bool blockingHit = false;
        return physx::PxSceneQueryExt::sweepMultiple(
            getScene(), geometry, pose, unitDir, opt.distance, flags, data, capacity,
            blockingHit, filterData, &getQueryFilterShader(), cache);
    });
}

ccstd::vector<RaycastResult> &PhysXWorld::sweepResult() {
    return _sweepHits;
}

bool PhysXWorld::sweepClosest(RaycastOptions &opt, const physx::PxGeometry &geometry, const physx::PxQuat &orientation) {
    _sweepClosest = {};
    physx::PxSweepHit hit;
    physx::PxQueryCache *cache = nullptr;
    const auto o = opt.origin;
    const auto ud = opt.unitDir;
    physx::PxVec3 origin{o.x, o.y, o.z};
    physx::PxVec3 unitDir{ud.x, ud.y, ud.z};
    if (!validQuery(origin, unitDir, opt)) return false;
    physx::PxTransform pose{origin, orientation};
    physx::PxHitFlags flags = physx::PxHitFlag::ePOSITION | physx::PxHitFlag::eNORMAL;
    physx::PxSceneQueryFilterData filterData;
    filterData.data.word0 = opt.mask;
    filterData.data.word3 = QUERY_FILTER | (opt.queryTrigger ? 0 : QUERY_CHECK_TRIGGER) | QUERY_SINGLE_HIT;
    filterData.flags = physx::PxQueryFlag::eSTATIC | physx::PxQueryFlag::eDYNAMIC | physx::PxQueryFlag::ePREFILTER;
    const auto result = physx::PxSceneQueryExt::sweepSingle(
        getScene(), geometry, pose, unitDir, opt.distance, flags,
        hit, filterData, &getQueryFilterShader(), cache, 0);
    if (result) {
        auto &r = sweepClosestResult();
        const auto &shapeIter = getPxShapeMap().find(reinterpret_cast<uintptr_t>(hit.shape));
        if (shapeIter == getPxShapeMap().end()) return false;
        r.shape = shapeIter->second;
        r.distance = hit.distance;
        pxSetVec3Ext(r.hitPoint, hit.position);
        pxSetVec3Ext(r.hitNormal, hit.normal);
    }
    return result;
}

RaycastResult &PhysXWorld::sweepClosestResult() {
    return _sweepClosest;
}

uint32_t PhysXWorld::addPXObject(physx::PxBase *object) {
    if (!object) return 0;
    if (_msPXObjectID == 0) {
        object->release();
        throw std::overflow_error("PhysX resource identifiers exhausted");
    }
    const auto id = _msPXObjectID++;
    try {
        _mPXObjects.emplace(id, object);
    } catch (...) {
        object->release();
        throw;
    }
    return id;
}

uint32_t PhysXWorld::addWrapperObject(uintptr_t wrapperObjectPtr) {
    uint32_t wrapprtObjectID = _msWrapperObjectID;
    _msWrapperObjectID++;
    assert(_msWrapperObjectID < 0xffffffff);

    _mWrapperObjects[wrapprtObjectID] = wrapperObjectPtr;
    return wrapprtObjectID;
};

void PhysXWorld::removeWrapperObject(uint32_t wrapperObjectID) {
    _mWrapperObjects.erase(wrapperObjectID);
}

uintptr_t PhysXWorld::getWrapperPtrWithObjectID(uint32_t wrapperObjectID) {
    if (wrapperObjectID == 0) {
        return 0;
    }
    auto const &iter = _mWrapperObjects.find(wrapperObjectID);
    if (iter == _mWrapperObjects.end())
        return 0;
    return iter->second;
};

} // namespace physics
} // namespace cc
