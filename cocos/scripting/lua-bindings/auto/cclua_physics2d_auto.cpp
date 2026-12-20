#include "cclua_physics2d_auto.hpp"
#include "base/ccConfig.h"
#if CC_USE_PHYSICS_2D
#include "lua_conversion/lua_conversion.hpp"
#include "cocos.h"

int lua_cc_physics2d_PhysicsShape_calculateDefaultMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:calculateDefaultMoment");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::calculateDefaultMoment);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_containsPoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:containsPoint");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsShape::containsPoint);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_getArea(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getArea");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getArea);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getBody(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getBody");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getBody);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getCategoryBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getCategoryBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getCategoryBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getCenter(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getCenter");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getCenter);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getCollisionBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getCollisionBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getCollisionBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getContactTestBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getContactTestBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getContactTestBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getDensity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getDensity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getDensity);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getFriction(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getFriction");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getFriction);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getGroup(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getGroup");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getGroup);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getMass(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getMass");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getMass);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getMaterial(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getMaterial");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getMaterial);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getMoment");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getMoment);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getOffset(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getOffset");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getOffset);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getRestitution(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getRestitution");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getRestitution);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getTag");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getTag);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_getType(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:getType");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::getType);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_isSensor(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:isSensor");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShape::isSensor);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShape_setCategoryBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setCategoryBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setCategoryBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setCollisionBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setCollisionBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setCollisionBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setContactTestBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setContactTestBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setContactTestBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setDensity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setDensity");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setDensity);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setFriction(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setFriction");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setFriction);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setGroup(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setGroup");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setGroup);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setMass(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setMass");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setMass);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setMaterial(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setMaterial");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setMaterial);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setMoment");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setMoment);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setRestitution(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setRestitution");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setRestitution);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setSensor(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setSensor");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setSensor);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShape_setTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShape", "cc.physics2d.PhysicsShape:setTag");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsShape::setTag);
	LUA_INVOKE_FOOTER("1");
}
int luaReg_Physics2D_ccphysics2dPhysicsShape(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShape, "PhysicsShape", "cc.physics2d.PhysicsShape",
		cc::physics2d::PhysicsShape, "cc.Ref",
		nullptr, nullptr);
	LUA_METHOD("calculateDefaultMoment", lua_cc_physics2d_PhysicsShape_calculateDefaultMoment);
	LUA_METHOD("containsPoint", lua_cc_physics2d_PhysicsShape_containsPoint);
	LUA_METHOD("getArea", lua_cc_physics2d_PhysicsShape_getArea);
	LUA_METHOD("getBody", lua_cc_physics2d_PhysicsShape_getBody);
	LUA_METHOD("getCategoryBitmask", lua_cc_physics2d_PhysicsShape_getCategoryBitmask);
	LUA_METHOD("getCenter", lua_cc_physics2d_PhysicsShape_getCenter);
	LUA_METHOD("getCollisionBitmask", lua_cc_physics2d_PhysicsShape_getCollisionBitmask);
	LUA_METHOD("getContactTestBitmask", lua_cc_physics2d_PhysicsShape_getContactTestBitmask);
	LUA_METHOD("getDensity", lua_cc_physics2d_PhysicsShape_getDensity);
	LUA_METHOD("getFriction", lua_cc_physics2d_PhysicsShape_getFriction);
	LUA_METHOD("getGroup", lua_cc_physics2d_PhysicsShape_getGroup);
	LUA_METHOD("getMass", lua_cc_physics2d_PhysicsShape_getMass);
	LUA_METHOD("getMaterial", lua_cc_physics2d_PhysicsShape_getMaterial);
	LUA_METHOD("getMoment", lua_cc_physics2d_PhysicsShape_getMoment);
	LUA_METHOD("getOffset", lua_cc_physics2d_PhysicsShape_getOffset);
	LUA_METHOD("getRestitution", lua_cc_physics2d_PhysicsShape_getRestitution);
	LUA_METHOD("getTag", lua_cc_physics2d_PhysicsShape_getTag);
	LUA_METHOD("getType", lua_cc_physics2d_PhysicsShape_getType);
	LUA_METHOD("isSensor", lua_cc_physics2d_PhysicsShape_isSensor);
	LUA_METHOD("setCategoryBitmask", lua_cc_physics2d_PhysicsShape_setCategoryBitmask);
	LUA_METHOD("setCollisionBitmask", lua_cc_physics2d_PhysicsShape_setCollisionBitmask);
	LUA_METHOD("setContactTestBitmask", lua_cc_physics2d_PhysicsShape_setContactTestBitmask);
	LUA_METHOD("setDensity", lua_cc_physics2d_PhysicsShape_setDensity);
	LUA_METHOD("setFriction", lua_cc_physics2d_PhysicsShape_setFriction);
	LUA_METHOD("setGroup", lua_cc_physics2d_PhysicsShape_setGroup);
	LUA_METHOD("setMass", lua_cc_physics2d_PhysicsShape_setMass);
	LUA_METHOD("setMaterial", lua_cc_physics2d_PhysicsShape_setMaterial);
	LUA_METHOD("setMoment", lua_cc_physics2d_PhysicsShape_setMoment);
	LUA_METHOD("setRestitution", lua_cc_physics2d_PhysicsShape_setRestitution);
	LUA_METHOD("setSensor", lua_cc_physics2d_PhysicsShape_setSensor);
	LUA_METHOD("setTag", lua_cc_physics2d_PhysicsShape_setTag);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeCircle_getRadius(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeCircle", "cc.physics2d.PhysicsShapeCircle:getRadius");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeCircle::getRadius);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShapeCircle_calculateArea(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeCircle", "cc.physics2d.PhysicsShapeCircle:calculateArea");
	LUA_TRY_INVOKE_R(1, static_cast<float(*)(float)>(&cc::physics2d::PhysicsShapeCircle::calculateArea));
	LUA_SINVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShapeCircle_calculateMoment(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeCircle", "cc.physics2d.PhysicsShapeCircle:calculateMoment");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsShapeCircle::calculateMoment);
	LUA_TRY_INVOKE_R(2, ([](float arg0,float arg1){{return cc::physics2d::PhysicsShapeCircle::calculateMoment(std::move(arg0),std::move(arg1));}}));
	LUA_SINVOKE_FOOTER("2,3");
}
int lua_cc_physics2d_PhysicsShapeCircle_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeCircle", "cc.physics2d.PhysicsShapeCircle:create");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsShapeCircle::create);
	LUA_TRY_INVOKE_R(2, ([](float arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsShapeCircle::create(std::move(arg0),arg1);}}));
	LUA_TRY_INVOKE_R(1, [](float arg0){{return cc::physics2d::PhysicsShapeCircle::create(std::move(arg0));}});
	LUA_SINVOKE_FOOTER("1,2,3");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeCircle(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeCircle, "PhysicsShapeCircle", "cc.physics2d.PhysicsShapeCircle",
		cc::physics2d::PhysicsShapeCircle, "cc.physics2d.PhysicsShape",
		nullptr, nullptr);
	LUA_METHOD("getRadius", lua_cc_physics2d_PhysicsShapeCircle_getRadius);
	LUA_METHOD("calculateArea", lua_cc_physics2d_PhysicsShapeCircle_calculateArea);
	LUA_METHOD("calculateMoment", lua_cc_physics2d_PhysicsShapeCircle_calculateMoment);
	LUA_METHOD("create", lua_cc_physics2d_PhysicsShapeCircle_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapePolygon_getPoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapePolygon", "cc.physics2d.PhysicsShapePolygon:getPoint");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsShapePolygon::getPoint);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsShapePolygon_getPointsCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapePolygon", "cc.physics2d.PhysicsShapePolygon:getPointsCount");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapePolygon::getPointsCount);
	LUA_INVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapePolygon(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapePolygon, "PhysicsShapePolygon", "cc.physics2d.PhysicsShapePolygon",
		cc::physics2d::PhysicsShapePolygon, "cc.physics2d.PhysicsShape",
		nullptr, nullptr);
	LUA_METHOD("getPoint", lua_cc_physics2d_PhysicsShapePolygon_getPoint);
	LUA_METHOD("getPointsCount", lua_cc_physics2d_PhysicsShapePolygon_getPointsCount);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeBox_getSize(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeBox", "cc.physics2d.PhysicsShapeBox:getSize");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeBox::getSize);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShapeBox_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeBox", "cc.physics2d.PhysicsShapeBox:create");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsShapeBox::create);
	LUA_TRY_INVOKE_R(3, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1,const cc::Vec2& arg2){{return cc::physics2d::PhysicsShapeBox::create(arg0,arg1,arg2);}}));
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsShapeBox::create(arg0,arg1);}}));
	LUA_TRY_INVOKE_R(1, [](const cc::Vec2& arg0){{return cc::physics2d::PhysicsShapeBox::create(arg0);}});
	LUA_SINVOKE_FOOTER("1,2,3,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeBox(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeBox, "PhysicsShapeBox", "cc.physics2d.PhysicsShapeBox",
		cc::physics2d::PhysicsShapeBox, "cc.physics2d.PhysicsShapePolygon",
		nullptr, nullptr);
	LUA_METHOD("getSize", lua_cc_physics2d_PhysicsShapeBox_getSize);
	LUA_METHOD("create", lua_cc_physics2d_PhysicsShapeBox_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeEdgeSegment_getPointA(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeEdgeSegment", "cc.physics2d.PhysicsShapeEdgeSegment:getPointA");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeEdgeSegment::getPointA);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShapeEdgeSegment_getPointB(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeEdgeSegment", "cc.physics2d.PhysicsShapeEdgeSegment:getPointB");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeEdgeSegment::getPointB);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsShapeEdgeSegment_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeEdgeSegment", "cc.physics2d.PhysicsShapeEdgeSegment:create");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsShapeEdgeSegment::create);
	LUA_TRY_INVOKE_R(3, ([](const cc::Vec2& arg0,const cc::Vec2& arg1,const cc::physics2d::PhysicsMaterial& arg2){{return cc::physics2d::PhysicsShapeEdgeSegment::create(arg0,arg1,arg2);}}));
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::Vec2& arg1){{return cc::physics2d::PhysicsShapeEdgeSegment::create(arg0,arg1);}}));
	LUA_SINVOKE_FOOTER("2,3,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeSegment(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeEdgeSegment, "PhysicsShapeEdgeSegment", "cc.physics2d.PhysicsShapeEdgeSegment",
		cc::physics2d::PhysicsShapeEdgeSegment, "cc.physics2d.PhysicsShape",
		nullptr, nullptr);
	LUA_METHOD("getPointA", lua_cc_physics2d_PhysicsShapeEdgeSegment_getPointA);
	LUA_METHOD("getPointB", lua_cc_physics2d_PhysicsShapeEdgeSegment_getPointB);
	LUA_METHOD("create", lua_cc_physics2d_PhysicsShapeEdgeSegment_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeEdgePolygon_getPointsCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeEdgePolygon", "cc.physics2d.PhysicsShapeEdgePolygon:getPointsCount");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeEdgePolygon::getPointsCount);
	LUA_INVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeEdgePolygon(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeEdgePolygon, "PhysicsShapeEdgePolygon", "cc.physics2d.PhysicsShapeEdgePolygon",
		cc::physics2d::PhysicsShapeEdgePolygon, "cc.physics2d.PhysicsShape",
		nullptr, nullptr);
	LUA_METHOD("getPointsCount", lua_cc_physics2d_PhysicsShapeEdgePolygon_getPointsCount);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeEdgeBox_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsShapeEdgeBox", "cc.physics2d.PhysicsShapeEdgeBox:create");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsShapeEdgeBox::create);
	LUA_TRY_INVOKE_R(3, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1,float arg2){{return cc::physics2d::PhysicsShapeEdgeBox::create(arg0,arg1,std::move(arg2));}}));
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsShapeEdgeBox::create(arg0,arg1);}}));
	LUA_TRY_INVOKE_R(1, [](const cc::Vec2& arg0){{return cc::physics2d::PhysicsShapeEdgeBox::create(arg0);}});
	LUA_SINVOKE_FOOTER("1,2,3,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeBox(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeEdgeBox, "PhysicsShapeEdgeBox", "cc.physics2d.PhysicsShapeEdgeBox",
		cc::physics2d::PhysicsShapeEdgeBox, "cc.physics2d.PhysicsShapeEdgePolygon",
		nullptr, nullptr);
	LUA_METHOD("create", lua_cc_physics2d_PhysicsShapeEdgeBox_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsShapeEdgeChain_getPointsCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsShapeEdgeChain", "cc.physics2d.PhysicsShapeEdgeChain:getPointsCount");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsShapeEdgeChain::getPointsCount);
	LUA_INVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeChain(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsShapeEdgeChain, "PhysicsShapeEdgeChain", "cc.physics2d.PhysicsShapeEdgeChain",
		cc::physics2d::PhysicsShapeEdgeChain, "cc.physics2d.PhysicsShape",
		nullptr, nullptr);
	LUA_METHOD("getPointsCount", lua_cc_physics2d_PhysicsShapeEdgeChain_getPointsCount);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsBody_addMass(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:addMass");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::addMass);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_addMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:addMoment");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::addMoment);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_addShape(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:addShape");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::PhysicsBody::addShape);
	LUA_TRY_INVOKE_R(1, ([](cc::physics2d::PhysicsBody* obj,cc::physics2d::PhysicsShape* arg0){{return obj->addShape(arg0);}}));
	LUA_INVOKE_FOOTER("1,2");
}
int lua_cc_physics2d_PhysicsBody_applyForce(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:applyForce");
	LUA_TRY_INVOKE(2, &cc::physics2d::PhysicsBody::applyForce);
	LUA_TRY_INVOKE(1, ([](cc::physics2d::PhysicsBody* obj,const cc::Vec2& arg0){{return obj->applyForce(arg0);}}));
	LUA_INVOKE_FOOTER("1,2");
}
int lua_cc_physics2d_PhysicsBody_applyImpulse(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:applyImpulse");
	LUA_TRY_INVOKE(2, &cc::physics2d::PhysicsBody::applyImpulse);
	LUA_TRY_INVOKE(1, ([](cc::physics2d::PhysicsBody* obj,const cc::Vec2& arg0){{return obj->applyImpulse(arg0);}}));
	LUA_INVOKE_FOOTER("1,2");
}
int lua_cc_physics2d_PhysicsBody_applyTorque(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:applyTorque");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::applyTorque);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_getAngularDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getAngularDamping");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getAngularDamping);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getAngularVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getAngularVelocity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getAngularVelocity);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getAngularVelocityLimit(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getAngularVelocityLimit");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getAngularVelocityLimit);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getCategoryBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getCategoryBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getCategoryBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getCollisionBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getCollisionBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getCollisionBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getContactTestBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getContactTestBitmask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getContactTestBitmask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getFirstShape(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getFirstShape");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getFirstShape);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getGroup(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getGroup");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getGroup);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getJoints(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getJoints");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getJoints);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getLinearDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getLinearDamping");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getLinearDamping);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getMass(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getMass");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getMass);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getMoment");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getMoment);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getNode(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getNode");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getNode);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getPosition(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getPosition");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getPosition);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getPositionOffset(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getPositionOffset");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getPositionOffset);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getRotation(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getRotation");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getRotation);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getRotationOffset(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getRotationOffset");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getRotationOffset);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getShape(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getShape");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsBody::getShape);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_getShapes(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getShapes");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getShapes);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getTag");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getTag);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getVelocity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getVelocity);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getVelocityAtLocalPoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getVelocityAtLocalPoint");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsBody::getVelocityAtLocalPoint);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_getVelocityAtWorldPoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getVelocityAtWorldPoint");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsBody::getVelocityAtWorldPoint);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_getVelocityLimit(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getVelocityLimit");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getVelocityLimit);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_getWorld(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:getWorld");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::getWorld);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_isDynamic(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:isDynamic");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::isDynamic);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_isGravityEnabled(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:isGravityEnabled");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::isGravityEnabled);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_isResting(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:isResting");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::isResting);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_isRotationEnabled(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:isRotationEnabled");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsBody::isRotationEnabled);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_local2World(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:local2World");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsBody::local2World);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_removeAllShapes(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:removeAllShapes");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::removeAllShapes);
	LUA_TRY_INVOKE(0, [](cc::physics2d::PhysicsBody* obj){{return obj->removeAllShapes();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_cc_physics2d_PhysicsBody_removeFromWorld(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:removeFromWorld");
	LUA_TRY_INVOKE(0, &cc::physics2d::PhysicsBody::removeFromWorld);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_removeShape(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:removeShape");
	LUA_TRY_INVOKE_OVERLOAD(2, (static_cast<void(cc::physics2d::PhysicsBody::*)(int, bool)>(&cc::physics2d::PhysicsBody::removeShape)));
	LUA_TRY_INVOKE_OVERLOAD(2, (static_cast<void(cc::physics2d::PhysicsBody::*)(cc::physics2d::PhysicsShape*, bool)>(&cc::physics2d::PhysicsBody::removeShape)));
	LUA_TRY_INVOKE_OVERLOAD(1, ([](cc::physics2d::PhysicsBody* obj,int arg0){{return obj->removeShape(std::move(arg0));}}));
	LUA_TRY_INVOKE_OVERLOAD(1, ([](cc::physics2d::PhysicsBody* obj,cc::physics2d::PhysicsShape* arg0){{return obj->removeShape(arg0);}}));
	LUA_INVOKE_FOOTER("1,2");
}
int lua_cc_physics2d_PhysicsBody_resetForces(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:resetForces");
	LUA_TRY_INVOKE(0, &cc::physics2d::PhysicsBody::resetForces);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsBody_setAngularDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setAngularDamping");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setAngularDamping);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setAngularVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setAngularVelocity");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setAngularVelocity);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setAngularVelocityLimit(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setAngularVelocityLimit");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setAngularVelocityLimit);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setCategoryBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setCategoryBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setCategoryBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setCollisionBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setCollisionBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setCollisionBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setContactTestBitmask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setContactTestBitmask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setContactTestBitmask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setDynamic(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setDynamic");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setDynamic);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setGravityEnable(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setGravityEnable");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setGravityEnable);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setGroup(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setGroup");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setGroup);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setLinearDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setLinearDamping");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setLinearDamping);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setMass(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setMass");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setMass);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setMoment(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setMoment");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setMoment);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setPositionOffset(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setPositionOffset");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setPositionOffset);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setResting(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setResting");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setResting);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setRotationEnable(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setRotationEnable");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setRotationEnable);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setRotationOffset(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setRotationOffset");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setRotationOffset);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setTag");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setTag);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setVelocity");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setVelocity);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_setVelocityLimit(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:setVelocityLimit");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsBody::setVelocityLimit);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_world2Local(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:world2Local");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsBody::world2Local);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsBody_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:create");
	LUA_TRY_INVOKE_R(2, (static_cast<cc::IntrusivePtr<cc::physics2d::PhysicsBody>(*)(float, float)>(&cc::physics2d::PhysicsBody::create)));
	LUA_TRY_INVOKE_R(1, static_cast<cc::IntrusivePtr<cc::physics2d::PhysicsBody>(*)(float)>(&cc::physics2d::PhysicsBody::create));
	LUA_TRY_INVOKE_R(0, static_cast<cc::IntrusivePtr<cc::physics2d::PhysicsBody>(*)()>(&cc::physics2d::PhysicsBody::create));
	LUA_SINVOKE_FOOTER("0,1,2");
}
int lua_cc_physics2d_PhysicsBody_createBox(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:createBox");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsBody::createBox);
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsBody::createBox(arg0,arg1);}}));
	LUA_TRY_INVOKE_R(1, [](const cc::Vec2& arg0){{return cc::physics2d::PhysicsBody::createBox(arg0);}});
	LUA_SINVOKE_FOOTER("1,2,3");
}
int lua_cc_physics2d_PhysicsBody_createCircle(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:createCircle");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsBody::createCircle);
	LUA_TRY_INVOKE_R(2, ([](float arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsBody::createCircle(std::move(arg0),arg1);}}));
	LUA_TRY_INVOKE_R(1, [](float arg0){{return cc::physics2d::PhysicsBody::createCircle(std::move(arg0));}});
	LUA_SINVOKE_FOOTER("1,2,3");
}
int lua_cc_physics2d_PhysicsBody_createEdgeBox(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:createEdgeBox");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsBody::createEdgeBox);
	LUA_TRY_INVOKE_R(3, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1,float arg2){{return cc::physics2d::PhysicsBody::createEdgeBox(arg0,arg1,std::move(arg2));}}));
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::physics2d::PhysicsMaterial& arg1){{return cc::physics2d::PhysicsBody::createEdgeBox(arg0,arg1);}}));
	LUA_TRY_INVOKE_R(1, [](const cc::Vec2& arg0){{return cc::physics2d::PhysicsBody::createEdgeBox(arg0);}});
	LUA_SINVOKE_FOOTER("1,2,3,4");
}
int lua_cc_physics2d_PhysicsBody_createEdgeSegment(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsBody", "cc.physics2d.PhysicsBody:createEdgeSegment");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsBody::createEdgeSegment);
	LUA_TRY_INVOKE_R(3, ([](const cc::Vec2& arg0,const cc::Vec2& arg1,const cc::physics2d::PhysicsMaterial& arg2){{return cc::physics2d::PhysicsBody::createEdgeSegment(arg0,arg1,arg2);}}));
	LUA_TRY_INVOKE_R(2, ([](const cc::Vec2& arg0,const cc::Vec2& arg1){{return cc::physics2d::PhysicsBody::createEdgeSegment(arg0,arg1);}}));
	LUA_SINVOKE_FOOTER("2,3,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsBody(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsBody, "PhysicsBody", "cc.physics2d.PhysicsBody",
		cc::physics2d::PhysicsBody, "cc.Component",
		nullptr, nullptr);
	LUA_METHOD("addMass", lua_cc_physics2d_PhysicsBody_addMass);
	LUA_METHOD("addMoment", lua_cc_physics2d_PhysicsBody_addMoment);
	LUA_METHOD("addShape", lua_cc_physics2d_PhysicsBody_addShape);
	LUA_METHOD("applyForce", lua_cc_physics2d_PhysicsBody_applyForce);
	LUA_METHOD("applyImpulse", lua_cc_physics2d_PhysicsBody_applyImpulse);
	LUA_METHOD("applyTorque", lua_cc_physics2d_PhysicsBody_applyTorque);
	LUA_METHOD("getAngularDamping", lua_cc_physics2d_PhysicsBody_getAngularDamping);
	LUA_METHOD("getAngularVelocity", lua_cc_physics2d_PhysicsBody_getAngularVelocity);
	LUA_METHOD("getAngularVelocityLimit", lua_cc_physics2d_PhysicsBody_getAngularVelocityLimit);
	LUA_METHOD("getCategoryBitmask", lua_cc_physics2d_PhysicsBody_getCategoryBitmask);
	LUA_METHOD("getCollisionBitmask", lua_cc_physics2d_PhysicsBody_getCollisionBitmask);
	LUA_METHOD("getContactTestBitmask", lua_cc_physics2d_PhysicsBody_getContactTestBitmask);
	LUA_METHOD("getFirstShape", lua_cc_physics2d_PhysicsBody_getFirstShape);
	LUA_METHOD("getGroup", lua_cc_physics2d_PhysicsBody_getGroup);
	LUA_METHOD("getJoints", lua_cc_physics2d_PhysicsBody_getJoints);
	LUA_METHOD("getLinearDamping", lua_cc_physics2d_PhysicsBody_getLinearDamping);
	LUA_METHOD("getMass", lua_cc_physics2d_PhysicsBody_getMass);
	LUA_METHOD("getMoment", lua_cc_physics2d_PhysicsBody_getMoment);
	LUA_METHOD("getNode", lua_cc_physics2d_PhysicsBody_getNode);
	LUA_METHOD("getPosition", lua_cc_physics2d_PhysicsBody_getPosition);
	LUA_METHOD("getPositionOffset", lua_cc_physics2d_PhysicsBody_getPositionOffset);
	LUA_METHOD("getRotation", lua_cc_physics2d_PhysicsBody_getRotation);
	LUA_METHOD("getRotationOffset", lua_cc_physics2d_PhysicsBody_getRotationOffset);
	LUA_METHOD("getShape", lua_cc_physics2d_PhysicsBody_getShape);
	LUA_METHOD("getShapes", lua_cc_physics2d_PhysicsBody_getShapes);
	LUA_METHOD("getTag", lua_cc_physics2d_PhysicsBody_getTag);
	LUA_METHOD("getVelocity", lua_cc_physics2d_PhysicsBody_getVelocity);
	LUA_METHOD("getVelocityAtLocalPoint", lua_cc_physics2d_PhysicsBody_getVelocityAtLocalPoint);
	LUA_METHOD("getVelocityAtWorldPoint", lua_cc_physics2d_PhysicsBody_getVelocityAtWorldPoint);
	LUA_METHOD("getVelocityLimit", lua_cc_physics2d_PhysicsBody_getVelocityLimit);
	LUA_METHOD("getWorld", lua_cc_physics2d_PhysicsBody_getWorld);
	LUA_METHOD("isDynamic", lua_cc_physics2d_PhysicsBody_isDynamic);
	LUA_METHOD("isGravityEnabled", lua_cc_physics2d_PhysicsBody_isGravityEnabled);
	LUA_METHOD("isResting", lua_cc_physics2d_PhysicsBody_isResting);
	LUA_METHOD("isRotationEnabled", lua_cc_physics2d_PhysicsBody_isRotationEnabled);
	LUA_METHOD("local2World", lua_cc_physics2d_PhysicsBody_local2World);
	LUA_METHOD("removeAllShapes", lua_cc_physics2d_PhysicsBody_removeAllShapes);
	LUA_METHOD("removeFromWorld", lua_cc_physics2d_PhysicsBody_removeFromWorld);
	LUA_METHOD("removeShape", lua_cc_physics2d_PhysicsBody_removeShape);
	LUA_METHOD("resetForces", lua_cc_physics2d_PhysicsBody_resetForces);
	LUA_METHOD("setAngularDamping", lua_cc_physics2d_PhysicsBody_setAngularDamping);
	LUA_METHOD("setAngularVelocity", lua_cc_physics2d_PhysicsBody_setAngularVelocity);
	LUA_METHOD("setAngularVelocityLimit", lua_cc_physics2d_PhysicsBody_setAngularVelocityLimit);
	LUA_METHOD("setCategoryBitmask", lua_cc_physics2d_PhysicsBody_setCategoryBitmask);
	LUA_METHOD("setCollisionBitmask", lua_cc_physics2d_PhysicsBody_setCollisionBitmask);
	LUA_METHOD("setContactTestBitmask", lua_cc_physics2d_PhysicsBody_setContactTestBitmask);
	LUA_METHOD("setDynamic", lua_cc_physics2d_PhysicsBody_setDynamic);
	LUA_METHOD("setGravityEnable", lua_cc_physics2d_PhysicsBody_setGravityEnable);
	LUA_METHOD("setGroup", lua_cc_physics2d_PhysicsBody_setGroup);
	LUA_METHOD("setLinearDamping", lua_cc_physics2d_PhysicsBody_setLinearDamping);
	LUA_METHOD("setMass", lua_cc_physics2d_PhysicsBody_setMass);
	LUA_METHOD("setMoment", lua_cc_physics2d_PhysicsBody_setMoment);
	LUA_METHOD("setPositionOffset", lua_cc_physics2d_PhysicsBody_setPositionOffset);
	LUA_METHOD("setResting", lua_cc_physics2d_PhysicsBody_setResting);
	LUA_METHOD("setRotationEnable", lua_cc_physics2d_PhysicsBody_setRotationEnable);
	LUA_METHOD("setRotationOffset", lua_cc_physics2d_PhysicsBody_setRotationOffset);
	LUA_METHOD("setTag", lua_cc_physics2d_PhysicsBody_setTag);
	LUA_METHOD("setVelocity", lua_cc_physics2d_PhysicsBody_setVelocity);
	LUA_METHOD("setVelocityLimit", lua_cc_physics2d_PhysicsBody_setVelocityLimit);
	LUA_METHOD("world2Local", lua_cc_physics2d_PhysicsBody_world2Local);
	LUA_METHOD("create", lua_cc_physics2d_PhysicsBody_create);
	LUA_METHOD("createBox", lua_cc_physics2d_PhysicsBody_createBox);
	LUA_METHOD("createCircle", lua_cc_physics2d_PhysicsBody_createCircle);
	LUA_METHOD("createEdgeBox", lua_cc_physics2d_PhysicsBody_createEdgeBox);
	LUA_METHOD("createEdgeSegment", lua_cc_physics2d_PhysicsBody_createEdgeSegment);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsContact_getEventCode(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContact", "cc.physics2d.PhysicsContact:getEventCode");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContact::getEventCode);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContact_getShapeA(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContact", "cc.physics2d.PhysicsContact:getShapeA");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContact::getShapeA);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContact_getShapeB(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContact", "cc.physics2d.PhysicsContact:getShapeB");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContact::getShapeB);
	LUA_INVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dPhysicsContact(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsContact, "PhysicsContact", "cc.physics2d.PhysicsContact",
		cc::physics2d::PhysicsContact, "cc.EventCustom",
		nullptr, nullptr);
	LUA_METHOD("getEventCode", lua_cc_physics2d_PhysicsContact_getEventCode);
	LUA_METHOD("getShapeA", lua_cc_physics2d_PhysicsContact_getShapeA);
	LUA_METHOD("getShapeB", lua_cc_physics2d_PhysicsContact_getShapeB);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsContactPreSolve_getFriction(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:getFriction");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPreSolve::getFriction);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPreSolve_getRestitution(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:getRestitution");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPreSolve::getRestitution);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPreSolve_getSurfaceVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:getSurfaceVelocity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPreSolve::getSurfaceVelocity);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPreSolve_ignore(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:ignore");
	LUA_TRY_INVOKE(0, &cc::physics2d::PhysicsContactPreSolve::ignore);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPreSolve_setFriction(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:setFriction");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsContactPreSolve::setFriction);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsContactPreSolve_setRestitution(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:setRestitution");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsContactPreSolve::setRestitution);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsContactPreSolve_setSurfaceVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve:setSurfaceVelocity");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsContactPreSolve::setSurfaceVelocity);
	LUA_INVOKE_FOOTER("1");
}
int luaReg_Physics2D_ccphysics2dPhysicsContactPreSolve(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsContactPreSolve, "PhysicsContactPreSolve", "cc.physics2d.PhysicsContactPreSolve",
		cc::physics2d::PhysicsContactPreSolve, "",
		nullptr, nullptr);
	LUA_METHOD("getFriction", lua_cc_physics2d_PhysicsContactPreSolve_getFriction);
	LUA_METHOD("getRestitution", lua_cc_physics2d_PhysicsContactPreSolve_getRestitution);
	LUA_METHOD("getSurfaceVelocity", lua_cc_physics2d_PhysicsContactPreSolve_getSurfaceVelocity);
	LUA_METHOD("ignore", lua_cc_physics2d_PhysicsContactPreSolve_ignore);
	LUA_METHOD("setFriction", lua_cc_physics2d_PhysicsContactPreSolve_setFriction);
	LUA_METHOD("setRestitution", lua_cc_physics2d_PhysicsContactPreSolve_setRestitution);
	LUA_METHOD("setSurfaceVelocity", lua_cc_physics2d_PhysicsContactPreSolve_setSurfaceVelocity);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsContactPostSolve_getFriction(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPostSolve", "cc.physics2d.PhysicsContactPostSolve:getFriction");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPostSolve::getFriction);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPostSolve_getRestitution(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPostSolve", "cc.physics2d.PhysicsContactPostSolve:getRestitution");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPostSolve::getRestitution);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsContactPostSolve_getSurfaceVelocity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsContactPostSolve", "cc.physics2d.PhysicsContactPostSolve:getSurfaceVelocity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsContactPostSolve::getSurfaceVelocity);
	LUA_INVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dPhysicsContactPostSolve(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsContactPostSolve, "PhysicsContactPostSolve", "cc.physics2d.PhysicsContactPostSolve",
		cc::physics2d::PhysicsContactPostSolve, "",
		nullptr, nullptr);
	LUA_METHOD("getFriction", lua_cc_physics2d_PhysicsContactPostSolve_getFriction);
	LUA_METHOD("getRestitution", lua_cc_physics2d_PhysicsContactPostSolve_getRestitution);
	LUA_METHOD("getSurfaceVelocity", lua_cc_physics2d_PhysicsContactPostSolve_getSurfaceVelocity);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_EventListenerPhysicsContact_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.EventListenerPhysicsContact", "cc.physics2d.EventListenerPhysicsContact:create");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::EventListenerPhysicsContact::create);
	LUA_SINVOKE_FOOTER("0");
}
int luaReg_Physics2D_ccphysics2dEventListenerPhysicsContact(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::EventListenerPhysicsContact, "EventListenerPhysicsContact", "cc.physics2d.EventListenerPhysicsContact",
		cc::physics2d::EventListenerPhysicsContact, "cc.EventListenerCustom",
		nullptr, nullptr);
	LUA_METHOD("create", lua_cc_physics2d_EventListenerPhysicsContact_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_EventListenerPhysicsContactWithBodies_hitTest(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithBodies", "cc.physics2d.EventListenerPhysicsContactWithBodies:hitTest");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::EventListenerPhysicsContactWithBodies::hitTest);
	LUA_INVOKE_FOOTER("2");
}
int lua_cc_physics2d_EventListenerPhysicsContactWithBodies_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithBodies", "cc.physics2d.EventListenerPhysicsContactWithBodies:create");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::EventListenerPhysicsContactWithBodies::create);
	LUA_SINVOKE_FOOTER("2");
}
int luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithBodies(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::EventListenerPhysicsContactWithBodies, "EventListenerPhysicsContactWithBodies", "cc.physics2d.EventListenerPhysicsContactWithBodies",
		cc::physics2d::EventListenerPhysicsContactWithBodies, "cc.physics2d.EventListenerPhysicsContact",
		nullptr, nullptr);
	LUA_METHOD("hitTest", lua_cc_physics2d_EventListenerPhysicsContactWithBodies_hitTest);
	LUA_METHOD("create", lua_cc_physics2d_EventListenerPhysicsContactWithBodies_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_EventListenerPhysicsContactWithShapes_hitTest(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithShapes", "cc.physics2d.EventListenerPhysicsContactWithShapes:hitTest");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::EventListenerPhysicsContactWithShapes::hitTest);
	LUA_INVOKE_FOOTER("2");
}
int lua_cc_physics2d_EventListenerPhysicsContactWithShapes_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithShapes", "cc.physics2d.EventListenerPhysicsContactWithShapes:create");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::EventListenerPhysicsContactWithShapes::create);
	LUA_SINVOKE_FOOTER("2");
}
int luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithShapes(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::EventListenerPhysicsContactWithShapes, "EventListenerPhysicsContactWithShapes", "cc.physics2d.EventListenerPhysicsContactWithShapes",
		cc::physics2d::EventListenerPhysicsContactWithShapes, "cc.physics2d.EventListenerPhysicsContact",
		nullptr, nullptr);
	LUA_METHOD("hitTest", lua_cc_physics2d_EventListenerPhysicsContactWithShapes_hitTest);
	LUA_METHOD("create", lua_cc_physics2d_EventListenerPhysicsContactWithShapes_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_EventListenerPhysicsContactWithGroup_hitTest(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithGroup", "cc.physics2d.EventListenerPhysicsContactWithGroup:hitTest");
	LUA_TRY_INVOKE_R(2, &cc::physics2d::EventListenerPhysicsContactWithGroup::hitTest);
	LUA_INVOKE_FOOTER("2");
}
int lua_cc_physics2d_EventListenerPhysicsContactWithGroup_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.EventListenerPhysicsContactWithGroup", "cc.physics2d.EventListenerPhysicsContactWithGroup:create");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::EventListenerPhysicsContactWithGroup::create);
	LUA_SINVOKE_FOOTER("1");
}
int luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithGroup(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::EventListenerPhysicsContactWithGroup, "EventListenerPhysicsContactWithGroup", "cc.physics2d.EventListenerPhysicsContactWithGroup",
		cc::physics2d::EventListenerPhysicsContactWithGroup, "cc.physics2d.EventListenerPhysicsContact",
		nullptr, nullptr);
	LUA_METHOD("hitTest", lua_cc_physics2d_EventListenerPhysicsContactWithGroup_hitTest);
	LUA_METHOD("create", lua_cc_physics2d_EventListenerPhysicsContactWithGroup_create);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJoint_getBodyA(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:getBodyA");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::getBodyA);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_getBodyB(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:getBodyB");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::getBodyB);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_getMaxForce(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:getMaxForce");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::getMaxForce);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_getTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:getTag");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::getTag);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_getWorld(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:getWorld");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::getWorld);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_isCollisionEnabled(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:isCollisionEnabled");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::isCollisionEnabled);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_isEnabled(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:isEnabled");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJoint::isEnabled);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_removeFormWorld(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:removeFormWorld");
	LUA_TRY_INVOKE(0, &cc::physics2d::PhysicsJoint::removeFormWorld);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJoint_setCollisionEnable(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:setCollisionEnable");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJoint::setCollisionEnable);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJoint_setEnable(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:setEnable");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJoint::setEnable);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJoint_setMaxForce(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:setMaxForce");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJoint::setMaxForce);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJoint_setTag(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJoint", "cc.physics2d.PhysicsJoint:setTag");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJoint::setTag);
	LUA_INVOKE_FOOTER("1");
}
int luaReg_Physics2D_ccphysics2dPhysicsJoint(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJoint, "PhysicsJoint", "cc.physics2d.PhysicsJoint",
		cc::physics2d::PhysicsJoint, "",
		nullptr, nullptr);
	LUA_METHOD("getBodyA", lua_cc_physics2d_PhysicsJoint_getBodyA);
	LUA_METHOD("getBodyB", lua_cc_physics2d_PhysicsJoint_getBodyB);
	LUA_METHOD("getMaxForce", lua_cc_physics2d_PhysicsJoint_getMaxForce);
	LUA_METHOD("getTag", lua_cc_physics2d_PhysicsJoint_getTag);
	LUA_METHOD("getWorld", lua_cc_physics2d_PhysicsJoint_getWorld);
	LUA_METHOD("isCollisionEnabled", lua_cc_physics2d_PhysicsJoint_isCollisionEnabled);
	LUA_METHOD("isEnabled", lua_cc_physics2d_PhysicsJoint_isEnabled);
	LUA_METHOD("removeFormWorld", lua_cc_physics2d_PhysicsJoint_removeFormWorld);
	LUA_METHOD("setCollisionEnable", lua_cc_physics2d_PhysicsJoint_setCollisionEnable);
	LUA_METHOD("setEnable", lua_cc_physics2d_PhysicsJoint_setEnable);
	LUA_METHOD("setMaxForce", lua_cc_physics2d_PhysicsJoint_setMaxForce);
	LUA_METHOD("setTag", lua_cc_physics2d_PhysicsJoint_setTag);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointFixed_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointFixed", "cc.physics2d.PhysicsJointFixed:construct");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsJointFixed::construct);
	LUA_SINVOKE_FOOTER("3");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointFixed(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointFixed, "PhysicsJointFixed", "cc.physics2d.PhysicsJointFixed",
		cc::physics2d::PhysicsJointFixed, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointFixed_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointLimit_getAnchr1(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:getAnchr1");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointLimit::getAnchr1);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointLimit_getAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:getAnchr2");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointLimit::getAnchr2);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointLimit_getMax(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:getMax");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointLimit::getMax);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointLimit_getMin(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:getMin");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointLimit::getMin);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointLimit_setAnchr1(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:setAnchr1");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointLimit::setAnchr1);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointLimit_setAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:setAnchr2");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointLimit::setAnchr2);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointLimit_setMax(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:setMax");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointLimit::setMax);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointLimit_setMin(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:setMin");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointLimit::setMin);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointLimit_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit:construct");
	LUA_TRY_INVOKE_R(6, (static_cast<cc::physics2d::PhysicsJointLimit*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*, const cc::Vec2&, const cc::Vec2&, float, float)>(&cc::physics2d::PhysicsJointLimit::construct)));
	LUA_TRY_INVOKE_R(4, (static_cast<cc::physics2d::PhysicsJointLimit*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*, const cc::Vec2&, const cc::Vec2&)>(&cc::physics2d::PhysicsJointLimit::construct)));
	LUA_SINVOKE_FOOTER("4,6");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointLimit(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointLimit, "PhysicsJointLimit", "cc.physics2d.PhysicsJointLimit",
		cc::physics2d::PhysicsJointLimit, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getAnchr1", lua_cc_physics2d_PhysicsJointLimit_getAnchr1);
	LUA_METHOD("getAnchr2", lua_cc_physics2d_PhysicsJointLimit_getAnchr2);
	LUA_METHOD("getMax", lua_cc_physics2d_PhysicsJointLimit_getMax);
	LUA_METHOD("getMin", lua_cc_physics2d_PhysicsJointLimit_getMin);
	LUA_METHOD("setAnchr1", lua_cc_physics2d_PhysicsJointLimit_setAnchr1);
	LUA_METHOD("setAnchr2", lua_cc_physics2d_PhysicsJointLimit_setAnchr2);
	LUA_METHOD("setMax", lua_cc_physics2d_PhysicsJointLimit_setMax);
	LUA_METHOD("setMin", lua_cc_physics2d_PhysicsJointLimit_setMin);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointLimit_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointPin_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointPin", "cc.physics2d.PhysicsJointPin:construct");
	LUA_TRY_INVOKE_R(4, (static_cast<cc::physics2d::PhysicsJointPin*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*, const cc::Vec2&, const cc::Vec2&)>(&cc::physics2d::PhysicsJointPin::construct)));
	LUA_TRY_INVOKE_R(3, (static_cast<cc::physics2d::PhysicsJointPin*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*, const cc::Vec2&)>(&cc::physics2d::PhysicsJointPin::construct)));
	LUA_SINVOKE_FOOTER("3,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointPin(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointPin, "PhysicsJointPin", "cc.physics2d.PhysicsJointPin",
		cc::physics2d::PhysicsJointPin, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointPin_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointDistance_getDistance(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointDistance", "cc.physics2d.PhysicsJointDistance:getDistance");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointDistance::getDistance);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointDistance_setDistance(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointDistance", "cc.physics2d.PhysicsJointDistance:setDistance");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointDistance::setDistance);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointDistance_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointDistance", "cc.physics2d.PhysicsJointDistance:construct");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsJointDistance::construct);
	LUA_SINVOKE_FOOTER("4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointDistance(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointDistance, "PhysicsJointDistance", "cc.physics2d.PhysicsJointDistance",
		cc::physics2d::PhysicsJointDistance, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getDistance", lua_cc_physics2d_PhysicsJointDistance_getDistance);
	LUA_METHOD("setDistance", lua_cc_physics2d_PhysicsJointDistance_setDistance);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointDistance_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointSpring_getAnchr1(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:getAnchr1");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointSpring::getAnchr1);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointSpring_getAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:getAnchr2");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointSpring::getAnchr2);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointSpring_getDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:getDamping");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointSpring::getDamping);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointSpring_getRestLength(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:getRestLength");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointSpring::getRestLength);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointSpring_getStiffness(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:getStiffness");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointSpring::getStiffness);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointSpring_setAnchr1(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:setAnchr1");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointSpring::setAnchr1);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointSpring_setAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:setAnchr2");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointSpring::setAnchr2);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointSpring_setDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:setDamping");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointSpring::setDamping);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointSpring_setRestLength(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:setRestLength");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointSpring::setRestLength);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointSpring_setStiffness(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:setStiffness");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointSpring::setStiffness);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointSpring_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring:construct");
	LUA_TRY_INVOKE_R(6, &cc::physics2d::PhysicsJointSpring::construct);
	LUA_SINVOKE_FOOTER("6");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointSpring(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointSpring, "PhysicsJointSpring", "cc.physics2d.PhysicsJointSpring",
		cc::physics2d::PhysicsJointSpring, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getAnchr1", lua_cc_physics2d_PhysicsJointSpring_getAnchr1);
	LUA_METHOD("getAnchr2", lua_cc_physics2d_PhysicsJointSpring_getAnchr2);
	LUA_METHOD("getDamping", lua_cc_physics2d_PhysicsJointSpring_getDamping);
	LUA_METHOD("getRestLength", lua_cc_physics2d_PhysicsJointSpring_getRestLength);
	LUA_METHOD("getStiffness", lua_cc_physics2d_PhysicsJointSpring_getStiffness);
	LUA_METHOD("setAnchr1", lua_cc_physics2d_PhysicsJointSpring_setAnchr1);
	LUA_METHOD("setAnchr2", lua_cc_physics2d_PhysicsJointSpring_setAnchr2);
	LUA_METHOD("setDamping", lua_cc_physics2d_PhysicsJointSpring_setDamping);
	LUA_METHOD("setRestLength", lua_cc_physics2d_PhysicsJointSpring_setRestLength);
	LUA_METHOD("setStiffness", lua_cc_physics2d_PhysicsJointSpring_setStiffness);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointSpring_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointGroove_getAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:getAnchr2");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointGroove::getAnchr2);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointGroove_getGrooveA(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:getGrooveA");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointGroove::getGrooveA);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointGroove_getGrooveB(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:getGrooveB");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointGroove::getGrooveB);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointGroove_setAnchr2(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:setAnchr2");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointGroove::setAnchr2);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointGroove_setGrooveA(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:setGrooveA");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointGroove::setGrooveA);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointGroove_setGrooveB(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:setGrooveB");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointGroove::setGrooveB);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointGroove_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove:construct");
	LUA_TRY_INVOKE_R(5, &cc::physics2d::PhysicsJointGroove::construct);
	LUA_SINVOKE_FOOTER("5");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointGroove(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointGroove, "PhysicsJointGroove", "cc.physics2d.PhysicsJointGroove",
		cc::physics2d::PhysicsJointGroove, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getAnchr2", lua_cc_physics2d_PhysicsJointGroove_getAnchr2);
	LUA_METHOD("getGrooveA", lua_cc_physics2d_PhysicsJointGroove_getGrooveA);
	LUA_METHOD("getGrooveB", lua_cc_physics2d_PhysicsJointGroove_getGrooveB);
	LUA_METHOD("setAnchr2", lua_cc_physics2d_PhysicsJointGroove_setAnchr2);
	LUA_METHOD("setGrooveA", lua_cc_physics2d_PhysicsJointGroove_setGrooveA);
	LUA_METHOD("setGrooveB", lua_cc_physics2d_PhysicsJointGroove_setGrooveB);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointGroove_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointRotarySpring_getDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:getDamping");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRotarySpring::getDamping);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_getRestAngle(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:getRestAngle");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRotarySpring::getRestAngle);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_getStiffness(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:getStiffness");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRotarySpring::getStiffness);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_setDamping(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:setDamping");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRotarySpring::setDamping);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_setRestAngle(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:setRestAngle");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRotarySpring::setRestAngle);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_setStiffness(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:setStiffness");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRotarySpring::setStiffness);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRotarySpring_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring:construct");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsJointRotarySpring::construct);
	LUA_SINVOKE_FOOTER("4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointRotarySpring(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointRotarySpring, "PhysicsJointRotarySpring", "cc.physics2d.PhysicsJointRotarySpring",
		cc::physics2d::PhysicsJointRotarySpring, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getDamping", lua_cc_physics2d_PhysicsJointRotarySpring_getDamping);
	LUA_METHOD("getRestAngle", lua_cc_physics2d_PhysicsJointRotarySpring_getRestAngle);
	LUA_METHOD("getStiffness", lua_cc_physics2d_PhysicsJointRotarySpring_getStiffness);
	LUA_METHOD("setDamping", lua_cc_physics2d_PhysicsJointRotarySpring_setDamping);
	LUA_METHOD("setRestAngle", lua_cc_physics2d_PhysicsJointRotarySpring_setRestAngle);
	LUA_METHOD("setStiffness", lua_cc_physics2d_PhysicsJointRotarySpring_setStiffness);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointRotarySpring_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointRotaryLimit_getMax(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit:getMax");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRotaryLimit::getMax);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRotaryLimit_getMin(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit:getMin");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRotaryLimit::getMin);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRotaryLimit_setMax(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit:setMax");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRotaryLimit::setMax);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRotaryLimit_setMin(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit:setMin");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRotaryLimit::setMin);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRotaryLimit_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit:construct");
	LUA_TRY_INVOKE_R(4, (static_cast<cc::physics2d::PhysicsJointRotaryLimit*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*, float, float)>(&cc::physics2d::PhysicsJointRotaryLimit::construct)));
	LUA_TRY_INVOKE_R(2, (static_cast<cc::physics2d::PhysicsJointRotaryLimit*(*)(cc::physics2d::PhysicsBody*, cc::physics2d::PhysicsBody*)>(&cc::physics2d::PhysicsJointRotaryLimit::construct)));
	LUA_SINVOKE_FOOTER("2,4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointRotaryLimit(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointRotaryLimit, "PhysicsJointRotaryLimit", "cc.physics2d.PhysicsJointRotaryLimit",
		cc::physics2d::PhysicsJointRotaryLimit, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getMax", lua_cc_physics2d_PhysicsJointRotaryLimit_getMax);
	LUA_METHOD("getMin", lua_cc_physics2d_PhysicsJointRotaryLimit_getMin);
	LUA_METHOD("setMax", lua_cc_physics2d_PhysicsJointRotaryLimit_setMax);
	LUA_METHOD("setMin", lua_cc_physics2d_PhysicsJointRotaryLimit_setMin);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointRotaryLimit_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointRatchet_getAngle(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:getAngle");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRatchet::getAngle);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRatchet_getPhase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:getPhase");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRatchet::getPhase);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRatchet_getRatchet(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:getRatchet");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointRatchet::getRatchet);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointRatchet_setAngle(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:setAngle");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRatchet::setAngle);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRatchet_setPhase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:setPhase");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRatchet::setPhase);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRatchet_setRatchet(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:setRatchet");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointRatchet::setRatchet);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointRatchet_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet:construct");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsJointRatchet::construct);
	LUA_SINVOKE_FOOTER("4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointRatchet(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointRatchet, "PhysicsJointRatchet", "cc.physics2d.PhysicsJointRatchet",
		cc::physics2d::PhysicsJointRatchet, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getAngle", lua_cc_physics2d_PhysicsJointRatchet_getAngle);
	LUA_METHOD("getPhase", lua_cc_physics2d_PhysicsJointRatchet_getPhase);
	LUA_METHOD("getRatchet", lua_cc_physics2d_PhysicsJointRatchet_getRatchet);
	LUA_METHOD("setAngle", lua_cc_physics2d_PhysicsJointRatchet_setAngle);
	LUA_METHOD("setPhase", lua_cc_physics2d_PhysicsJointRatchet_setPhase);
	LUA_METHOD("setRatchet", lua_cc_physics2d_PhysicsJointRatchet_setRatchet);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointRatchet_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointGear_getPhase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGear", "cc.physics2d.PhysicsJointGear:getPhase");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointGear::getPhase);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointGear_getRatio(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGear", "cc.physics2d.PhysicsJointGear:getRatio");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointGear::getRatio);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointGear_setPhase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGear", "cc.physics2d.PhysicsJointGear:setPhase");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointGear::setPhase);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointGear_setRatio(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointGear", "cc.physics2d.PhysicsJointGear:setRatio");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointGear::setRatio);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointGear_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointGear", "cc.physics2d.PhysicsJointGear:construct");
	LUA_TRY_INVOKE_R(4, &cc::physics2d::PhysicsJointGear::construct);
	LUA_SINVOKE_FOOTER("4");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointGear(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointGear, "PhysicsJointGear", "cc.physics2d.PhysicsJointGear",
		cc::physics2d::PhysicsJointGear, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getPhase", lua_cc_physics2d_PhysicsJointGear_getPhase);
	LUA_METHOD("getRatio", lua_cc_physics2d_PhysicsJointGear_getRatio);
	LUA_METHOD("setPhase", lua_cc_physics2d_PhysicsJointGear_setPhase);
	LUA_METHOD("setRatio", lua_cc_physics2d_PhysicsJointGear_setRatio);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointGear_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsJointMotor_getRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointMotor", "cc.physics2d.PhysicsJointMotor:getRate");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsJointMotor::getRate);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsJointMotor_setRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsJointMotor", "cc.physics2d.PhysicsJointMotor:setRate");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsJointMotor::setRate);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsJointMotor_construct(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("cc.physics2d.PhysicsJointMotor", "cc.physics2d.PhysicsJointMotor:construct");
	LUA_TRY_INVOKE_R(3, &cc::physics2d::PhysicsJointMotor::construct);
	LUA_SINVOKE_FOOTER("3");
}
int luaReg_Physics2D_ccphysics2dPhysicsJointMotor(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsJointMotor, "PhysicsJointMotor", "cc.physics2d.PhysicsJointMotor",
		cc::physics2d::PhysicsJointMotor, "cc.physics2d.PhysicsJoint",
		nullptr, nullptr);
	LUA_METHOD("getRate", lua_cc_physics2d_PhysicsJointMotor_getRate);
	LUA_METHOD("setRate", lua_cc_physics2d_PhysicsJointMotor_setRate);
	LUA_METHOD("construct", lua_cc_physics2d_PhysicsJointMotor_construct);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
int lua_cc_physics2d_PhysicsWorld_addJoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:addJoint");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::addJoint);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_getAllBodies(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getAllBodies");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getAllBodies);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getBody(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getBody");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsWorld::getBody);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_getDebugDrawMask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getDebugDrawMask");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getDebugDrawMask);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getFixedUpdateRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getFixedUpdateRate");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getFixedUpdateRate);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getGravity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getGravity");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getGravity);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getShape(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getShape");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsWorld::getShape);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_getShapes(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getShapes");
	LUA_TRY_INVOKE_R(1, &cc::physics2d::PhysicsWorld::getShapes);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_getSpeed(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getSpeed");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getSpeed);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getSubsteps(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getSubsteps");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getSubsteps);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_getUpdateRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:getUpdateRate");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::getUpdateRate);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_isAutoStep(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:isAutoStep");
	LUA_TRY_INVOKE_R(0, &cc::physics2d::PhysicsWorld::isAutoStep);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_removeAllBodies(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:removeAllBodies");
	LUA_TRY_INVOKE(0, &cc::physics2d::PhysicsWorld::removeAllBodies);
	LUA_INVOKE_FOOTER("0");
}
int lua_cc_physics2d_PhysicsWorld_removeAllJoints(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:removeAllJoints");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::removeAllJoints);
	LUA_TRY_INVOKE(0, [](cc::physics2d::PhysicsWorld* obj){{return obj->removeAllJoints();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_cc_physics2d_PhysicsWorld_removeBody(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:removeBody");
	LUA_TRY_INVOKE_OVERLOAD(1, static_cast<void(cc::physics2d::PhysicsWorld::*)(int)>(&cc::physics2d::PhysicsWorld::removeBody));
	LUA_TRY_INVOKE_OVERLOAD(1, static_cast<void(cc::physics2d::PhysicsWorld::*)(cc::physics2d::PhysicsBody*)>(&cc::physics2d::PhysicsWorld::removeBody));
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_removeJoint(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:removeJoint");
	LUA_TRY_INVOKE(2, &cc::physics2d::PhysicsWorld::removeJoint);
	LUA_TRY_INVOKE(1, ([](cc::physics2d::PhysicsWorld* obj,cc::physics2d::PhysicsJoint* arg0){{return obj->removeJoint(arg0);}}));
	LUA_INVOKE_FOOTER("1,2");
}
int lua_cc_physics2d_PhysicsWorld_setAutoStep(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setAutoStep");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setAutoStep);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setDebugDrawMask(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setDebugDrawMask");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setDebugDrawMask);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setFixedUpdateRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setFixedUpdateRate");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setFixedUpdateRate);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setGravity(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setGravity");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setGravity);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setPostUpdateCallback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setPostUpdateCallback");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setPostUpdateCallback);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setPreUpdateCallback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setPreUpdateCallback");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setPreUpdateCallback);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setSpeed(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setSpeed");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setSpeed);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setSubsteps(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setSubsteps");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setSubsteps);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_setUpdateRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:setUpdateRate");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::setUpdateRate);
	LUA_INVOKE_FOOTER("1");
}
int lua_cc_physics2d_PhysicsWorld_step(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("cc.physics2d.PhysicsWorld", "cc.physics2d.PhysicsWorld:step");
	LUA_TRY_INVOKE(1, &cc::physics2d::PhysicsWorld::step);
	LUA_INVOKE_FOOTER("1");
}
int luaReg_Physics2D_ccphysics2dPhysicsWorld(lua_State* lua_S)
{
	LUA_ENTRY("cc");
	LUA_ENTRY("physics2d");
	LUA_CLS_DEF_BASE(cc::physics2d::PhysicsWorld, "PhysicsWorld", "cc.physics2d.PhysicsWorld",
		cc::physics2d::PhysicsWorld, "",
		nullptr, nullptr);
	LUA_METHOD("addJoint", lua_cc_physics2d_PhysicsWorld_addJoint);
	LUA_METHOD("getAllBodies", lua_cc_physics2d_PhysicsWorld_getAllBodies);
	LUA_METHOD("getBody", lua_cc_physics2d_PhysicsWorld_getBody);
	LUA_METHOD("getDebugDrawMask", lua_cc_physics2d_PhysicsWorld_getDebugDrawMask);
	LUA_METHOD("getFixedUpdateRate", lua_cc_physics2d_PhysicsWorld_getFixedUpdateRate);
	LUA_METHOD("getGravity", lua_cc_physics2d_PhysicsWorld_getGravity);
	LUA_METHOD("getShape", lua_cc_physics2d_PhysicsWorld_getShape);
	LUA_METHOD("getShapes", lua_cc_physics2d_PhysicsWorld_getShapes);
	LUA_METHOD("getSpeed", lua_cc_physics2d_PhysicsWorld_getSpeed);
	LUA_METHOD("getSubsteps", lua_cc_physics2d_PhysicsWorld_getSubsteps);
	LUA_METHOD("getUpdateRate", lua_cc_physics2d_PhysicsWorld_getUpdateRate);
	LUA_METHOD("isAutoStep", lua_cc_physics2d_PhysicsWorld_isAutoStep);
	LUA_METHOD("removeAllBodies", lua_cc_physics2d_PhysicsWorld_removeAllBodies);
	LUA_METHOD("removeAllJoints", lua_cc_physics2d_PhysicsWorld_removeAllJoints);
	LUA_METHOD("removeBody", lua_cc_physics2d_PhysicsWorld_removeBody);
	LUA_METHOD("removeJoint", lua_cc_physics2d_PhysicsWorld_removeJoint);
	LUA_METHOD("setAutoStep", lua_cc_physics2d_PhysicsWorld_setAutoStep);
	LUA_METHOD("setDebugDrawMask", lua_cc_physics2d_PhysicsWorld_setDebugDrawMask);
	LUA_METHOD("setFixedUpdateRate", lua_cc_physics2d_PhysicsWorld_setFixedUpdateRate);
	LUA_METHOD("setGravity", lua_cc_physics2d_PhysicsWorld_setGravity);
	LUA_METHOD("setPostUpdateCallback", lua_cc_physics2d_PhysicsWorld_setPostUpdateCallback);
	LUA_METHOD("setPreUpdateCallback", lua_cc_physics2d_PhysicsWorld_setPreUpdateCallback);
	LUA_METHOD("setSpeed", lua_cc_physics2d_PhysicsWorld_setSpeed);
	LUA_METHOD("setSubsteps", lua_cc_physics2d_PhysicsWorld_setSubsteps);
	LUA_METHOD("setUpdateRate", lua_cc_physics2d_PhysicsWorld_setUpdateRate);
	LUA_METHOD("step", lua_cc_physics2d_PhysicsWorld_step);
	LUA_CLS_END();
	LUA_ENTRY_END(2);
	return 0;
}
#endif

int register_all_cc_physics2d(lua_State* lua_S)
{
#include "base/ccConfig.h"
#if CC_USE_PHYSICS_2D
	tolua_open(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShape(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeCircle(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapePolygon(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeBox(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeSegment(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeEdgePolygon(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeBox(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsShapeEdgeChain(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsBody(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsContact(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsContactPreSolve(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsContactPostSolve(lua_S);
	luaReg_Physics2D_ccphysics2dEventListenerPhysicsContact(lua_S);
	luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithBodies(lua_S);
	luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithShapes(lua_S);
	luaReg_Physics2D_ccphysics2dEventListenerPhysicsContactWithGroup(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJoint(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointFixed(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointLimit(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointPin(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointDistance(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointSpring(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointGroove(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointRotarySpring(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointRotaryLimit(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointRatchet(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointGear(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsJointMotor(lua_S);
	luaReg_Physics2D_ccphysics2dPhysicsWorld(lua_S);
	return 0;
#else
	return 0;
#endif
}
