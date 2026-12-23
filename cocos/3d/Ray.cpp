/****************************************************************************
Copyright (c) 2014-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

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

#include "3d/Ray.h"
#include <algorithm>
#include <cmath>
#include <limits>

NS_CC_BEGIN

Ray::Ray() : _direction(0, 0, 1) {}

Ray::Ray(const Ray& ray)
{
    set(ray._origin, ray._direction);
}

Ray::Ray(const Vec3& origin, const Vec3& direction)
{
    set(origin, direction);
}

Ray::~Ray() {}

std::optional<float> Ray::intersectDistance(const AABB& box) const
{
    if (box.isEmpty())
        return std::nullopt;
    float enter = 0.0f;
    float exit = (std::numeric_limits<float>::max)();
    const auto clip = [&](float origin, float direction, float low, float high) {
        if (!std::isfinite(origin) || !std::isfinite(direction) || !std::isfinite(low) || !std::isfinite(high))
            return false;
        if (direction == 0.0f)
            return low <= origin && origin <= high;
        float a = (low - origin) / direction;
        float b = (high - origin) / direction;
        if (a > b)
            std::swap(a, b);
        enter = std::max(enter, a);
        exit = std::min(exit, b);
        return enter <= exit;
    };
    const auto& low = box.getMin();
    const auto& high = box.getMax();
    if (!clip(_origin.x, _direction.x, low.x, high.x) ||
        !clip(_origin.y, _direction.y, low.y, high.y) ||
        !clip(_origin.z, _direction.z, low.z, high.z))
        return std::nullopt;
    return enter;
}

std::optional<float> Ray::intersectDistance(const OBB& obb) const
{
    const AABB aabb(-obb.getExtents(), obb.getExtents());

    Ray ray;
    ray._direction = _direction;
    ray._origin    = _origin;

    Mat4 mat = Mat4::IDENTITY;
    mat.m[0] = obb.getXAxis().x;
    mat.m[1] = obb.getXAxis().y;
    mat.m[2] = obb.getXAxis().z;

    mat.m[4] = obb.getYAxis().x;
    mat.m[5] = obb.getYAxis().y;
    mat.m[6] = obb.getYAxis().z;

    mat.m[8]  = obb.getZAxis().x;
    mat.m[9]  = obb.getZAxis().y;
    mat.m[10] = obb.getZAxis().z;

    mat.m[12] = obb.getCenter().x;
    mat.m[13] = obb.getCenter().y;
    mat.m[14] = obb.getCenter().z;

    if (!mat.inverse())
        return std::nullopt;

    ray.transform(mat);

    return ray.intersectDistance(aabb);
}

float Ray::dist(const Plane& plane) const
{
    float ndd = Vec3::dot(plane.getNormal(), _direction);
    if (ndd == 0)
        return 0.0f;
    float ndo = Vec3::dot(plane.getNormal(), _origin);
    return (plane.getDist() - ndo) / ndd;
}

Vec3 Ray::intersects(const Plane& plane) const
{
    float dis = this->dist(plane);
    return _origin + dis * _direction;
}

void Ray::set(const Vec3& origin, const Vec3& direction)
{
    _origin    = origin;
    _direction = direction;
    _direction.normalize();
}

void Ray::transform(const Mat4& matrix)
{
    matrix.transformPoint(&_origin);
    matrix.transformVector(&_direction);
    _direction.normalize();
}

NS_CC_END
