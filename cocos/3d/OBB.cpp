/****************************************************************************
 Copyright (c) 2014-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

 https://axmolengine.github.io/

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

#include "3d/OBB.h"
#include <algorithm>
#include <cmath>

NS_CC_BEGIN

#define ROTATE(a, i, j, k, l)                        \
    g              = a.m[i + 4 * j];                 \
    h              = a.m[k + 4 * l];                 \
    a.m[i + 4 * j] = (float)(g - s * (h + g * tau)); \
    a.m[k + 4 * l] = (float)(h + s * (g - h * tau));

static Mat4 covarianceMatrix(std::span<const Vec3> points)
{
    // Center in double precision before accumulating, especially for small clouds
    // far from the origin. A common scale preserves the eigenvectors.
    double x = 0, y = 0, z = 0;
    for (const auto& point : points)
    {
        x += point.x;
        y += point.y;
        z += point.z;
    }
    x /= points.size();
    y /= points.size();
    z /= points.size();

    double xx = 0, yy = 0, zz = 0, xy = 0, xz = 0, yz = 0;
    for (const auto& point : points)
    {
        const double dx = point.x - x, dy = point.y - y, dz = point.z - z;
        xx += dx * dx;
        yy += dy * dy;
        zz += dz * dz;
        xy += dx * dy;
        xz += dx * dz;
        yz += dy * dz;
    }
    const double scale = xx + yy + zz;
    if (scale == 0)
        return Mat4::IDENTITY;
    Mat4 covariance = Mat4::IDENTITY;
    covariance.m[0] = static_cast<float>(xx / scale);
    covariance.m[5] = static_cast<float>(yy / scale);
    covariance.m[10] = static_cast<float>(zz / scale);
    covariance.m[1] = covariance.m[4] = static_cast<float>(xy / scale);
    covariance.m[2] = covariance.m[8] = static_cast<float>(xz / scale);
    covariance.m[6] = covariance.m[9] = static_cast<float>(yz / scale);
    return covariance;
}

static float& _getElement(Vec3& point, int index)
{
    if (index == 0)
        return point.x;
    if (index == 1)
        return point.y;
    if (index == 2)
        return point.z;

    CC_ASSERT(0);
    return point.x;
}

static void _getEigenVectors(Mat4* vout, Vec3* dout, Mat4 a)
{
    int n = 3;
    int j, iq, ip, i;
    double tresh, theta, tau, t, sm, s, h, g, c;
    int nrot;
    Vec3 b;
    Vec3 z;
    Mat4 v;
    Vec3 d;

    v = Mat4::IDENTITY;
    for (ip = 0; ip < n; ip++)
    {
        _getElement(b, ip) = a.m[ip + 4 * ip];
        _getElement(d, ip) = a.m[ip + 4 * ip];
        _getElement(z, ip) = 0.0;
    }

    nrot = 0;

    for (i = 0; i < 50; i++)
    {
        sm = 0.0;
        for (ip = 0; ip < n; ip++)
            for (iq = ip + 1; iq < n; iq++)
                sm += fabs(a.m[ip + 4 * iq]);
        if (fabs(sm) < FLT_EPSILON)
        {
            v.transpose();
            *vout = v;
            *dout = d;
            return;
        }

        if (i < 3)
            tresh = 0.2 * sm / (n * n);
        else
            tresh = 0.0;

        for (ip = 0; ip < n; ip++)
        {
            for (iq = ip + 1; iq < n; iq++)
            {
                g          = 100.0 * fabs(a.m[ip + iq * 4]);
                float dmip = _getElement(d, ip);
                float dmiq = _getElement(d, iq);

                if (i > 3 && fabs(dmip) + g == fabs(dmip) && fabs(dmiq) + g == fabs(dmiq))
                {
                    a.m[ip + 4 * iq] = 0.0;
                }
                else if (fabs(a.m[ip + 4 * iq]) > tresh)
                {
                    h = dmiq - dmip;
                    if (fabs(h) + g == fabs(h))
                    {
                        t = (a.m[ip + 4 * iq]) / h;
                    }
                    else
                    {
                        theta = 0.5 * h / (a.m[ip + 4 * iq]);
                        t     = 1.0 / (fabs(theta) + sqrt(1.0 + theta * theta));
                        if (theta < 0.0)
                            t = -t;
                    }
                    c   = 1.0 / sqrt(1 + t * t);
                    s   = t * c;
                    tau = s / (1.0 + c);
                    h   = t * a.m[ip + 4 * iq];
                    _getElement(z, ip) -= (float)h;
                    _getElement(z, iq) += (float)h;
                    _getElement(d, ip) -= (float)h;
                    _getElement(d, iq) += (float)h;
                    a.m[ip + 4 * iq] = 0.0;
                    for (j = 0; j < ip; j++)
                    {
                        ROTATE(a, j, ip, j, iq);
                    }
                    for (j = ip + 1; j < iq; j++)
                    {
                        ROTATE(a, ip, j, j, iq);
                    }
                    for (j = iq + 1; j < n; j++)
                    {
                        ROTATE(a, ip, j, iq, j);
                    }
                    for (j = 0; j < n; j++)
                    {
                        ROTATE(v, j, ip, j, iq);
                    }
                    nrot++;
                }
            }
        }

        for (ip = 0; ip < n; ip++)
        {
            _getElement(b, ip) += _getElement(z, ip);
            _getElement(d, ip) = _getElement(b, ip);
            _getElement(z, ip) = 0.0f;
        }
    }

    v.transpose();
    *vout = v;
    *dout = d;
    return;
}

OBB::OBB()
{
    reset();
}

OBB::OBB(const AABB& aabb)
{
    reset();

    _center = (aabb.getMin() + aabb.getMax());
    _center.scale(0.5f);
    _xAxis.set(1.0f, 0.0f, 0.0f);
    _yAxis.set(0.0f, 1.0f, 0.0f);
    _zAxis.set(0.0f, 0.0f, 1.0f);

    _extents = aabb.getMax() - aabb.getMin();
    _extents.scale(0.5f);

    computeExtAxis();
}

std::optional<OBB> OBB::fromPoints(std::span<const Vec3> points)
{
    if (points.empty())
        return std::nullopt;
    for (const auto& point : points)
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
            return std::nullopt;

    Mat4 toLocal;
    Vec3 eigenvalues;
    _getEigenVectors(&toLocal, &eigenvalues, covarianceMatrix(points));
    AABB bounds;
    for (const auto& point : points)
        bounds.expandToInclude(toLocal * point);

    toLocal.transpose();
    const auto& low = bounds.getMin();
    const auto& high = bounds.getMax();
    const Vec3 center = toLocal * (low * 0.5f + high * 0.5f);
    const auto x = Vec3(toLocal.m[0], toLocal.m[1], toLocal.m[2]).getNormalized();
    const auto y = Vec3(toLocal.m[4], toLocal.m[5], toLocal.m[6]).getNormalized();
    const auto z = Vec3(toLocal.m[8], toLocal.m[9], toLocal.m[10]).getNormalized();
    // Use the same projections as containPoint, including for flat or collinear clouds.
    Vec3 extents = Vec3::ZERO;
    for (const auto& point : points)
    {
        const auto delta = point - center;
        const Vec3 distance(std::abs(delta.dot(x)), std::abs(delta.dot(y)), std::abs(delta.dot(z)));
        if (!std::isfinite(distance.x) || !std::isfinite(distance.y) || !std::isfinite(distance.z))
            return std::nullopt;
        extents.x = std::max(extents.x, distance.x);
        extents.y = std::max(extents.y, distance.y);
        extents.z = std::max(extents.z, distance.z);
    }
    OBB box;
    box.set(center, x, y, z, extents);
    return box;
}

bool OBB::containPoint(const Vec3& point) const
{
    Vec3 vd = point - _center;

    float d = vd.dot(_xAxis);
    if (d > _extents.x || d < -_extents.x)
        return false;

    d = vd.dot(_yAxis);
    if (d > _extents.y || d < -_extents.y)
        return false;

    d = vd.dot(_zAxis);
    if (d > _extents.z || d < -_extents.z)
        return false;

    return true;
}

void OBB::set(const Vec3& center, const Vec3& xAxis, const Vec3& yAxis, const Vec3& zAxis, const Vec3& extents)
{
    _center  = center;
    _xAxis   = xAxis;
    _yAxis   = yAxis;
    _zAxis   = zAxis;
    _extents = extents;
    computeExtAxis();
}

void OBB::reset()
{
    memset(this, 0, sizeof(OBB));
}

std::array<Vec3, 8> OBB::getCorners() const
{
    std::array<Vec3, 8> verts;
    verts[0] = _center - _extentX + _extentY + _extentZ;  // left top front
    verts[1] = _center - _extentX - _extentY + _extentZ;  // left bottom front
    verts[2] = _center + _extentX - _extentY + _extentZ;  // right bottom front
    verts[3] = _center + _extentX + _extentY + _extentZ;  // right top front

    verts[4] = _center + _extentX + _extentY - _extentZ;  // right top back
    verts[5] = _center + _extentX - _extentY - _extentZ;  // right bottom back
    verts[6] = _center - _extentX - _extentY - _extentZ;  // left bottom back
    verts[7] = _center - _extentX + _extentY - _extentZ;  // left top back
    return verts;
}

float OBB::projectPoint(const Vec3& point, const Vec3& axis) const
{
    float dot = axis.dot(point);
    float ret = dot * point.length();
    return ret;
}

void OBB::getInterval(const OBB& box, const Vec3& axis, float& min, float& max) const
{
    const auto corners = box.getCorners();
    float value;
    min = max = projectPoint(axis, corners[0]);
    for (int i = 1; i < 8; i++)
    {
        value = projectPoint(axis, corners[i]);
        min   = MIN(min, value);
        max   = MAX(max, value);
    }
}

Vec3 OBB::getEdgeDirection(int index) const
{
    const auto corners = getCorners();

    Vec3 tmpLine;
    switch (index)
    {
    case 0:  // edge with x axis
        tmpLine = corners[5] - corners[6];
        tmpLine.normalize();
        break;
    case 1:  // edge with y axis
        tmpLine = corners[7] - corners[6];
        tmpLine.normalize();
        break;
    case 2:  // edge with z axis
        tmpLine = corners[1] - corners[6];
        tmpLine.normalize();
        break;
    default:
        CCASSERT(0, "Invalid index!");
        break;
    }
    return tmpLine;
}

Vec3 OBB::getFaceDirection(int index) const
{
    const auto corners = getCorners();

    Vec3 faceDirection, v0, v1;
    switch (index)
    {
    case 0:  // front and back
        v0 = corners[2] - corners[1];
        v1 = corners[0] - corners[1];
        Vec3::cross(v0, v1, &faceDirection);
        faceDirection.normalize();
        break;
    case 1:  // left and right
        v0 = corners[5] - corners[2];
        v1 = corners[3] - corners[2];
        Vec3::cross(v0, v1, &faceDirection);
        faceDirection.normalize();
        break;
    case 2:  // top and bottom
        v0 = corners[1] - corners[2];
        v1 = corners[5] - corners[2];
        Vec3::cross(v0, v1, &faceDirection);
        faceDirection.normalize();
        break;
    default:
        CCASSERT(0, "Invalid index!");
        break;
    }
    return faceDirection;
}

bool OBB::intersects(const OBB& box) const
{
    float min1, max1, min2, max2;
    for (int i = 0; i < 3; i++)
    {
        getInterval(*this, getFaceDirection(i), min1, max1);
        getInterval(box, getFaceDirection(i), min2, max2);
        if (max1 < min2 || max2 < min1)
            return false;
    }

    for (int i = 0; i < 3; i++)
    {
        getInterval(*this, box.getFaceDirection(i), min1, max1);
        getInterval(box, box.getFaceDirection(i), min2, max2);
        if (max1 < min2 || max2 < min1)
            return false;
    }

    for (int i = 0; i < 3; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            Vec3 axis;
            Vec3::cross(getEdgeDirection(i), box.getEdgeDirection(j), &axis);
            getInterval(*this, axis, min1, max1);
            getInterval(box, axis, min2, max2);
            if (max1 < min2 || max2 < min1)
                return false;
        }
    }

    return true;
}

void OBB::transform(const Mat4& mat)
{
    Vec4 newcenter = mat * Vec4(_center.x, _center.y, _center.z, 1.0f);  // center;
    _center.x      = newcenter.x;
    _center.y      = newcenter.y;
    _center.z      = newcenter.z;

    _xAxis = mat * _xAxis;
    _yAxis = mat * _yAxis;
    _zAxis = mat * _zAxis;

    _xAxis.normalize();
    _yAxis.normalize();
    _zAxis.normalize();

    Vec3 scale, trans;
    Quaternion quat;
    mat.decompose(&scale, &quat, &trans);

    _extents.x *= scale.x;
    _extents.y *= scale.y;
    _extents.z *= scale.z;

    computeExtAxis();
}

NS_CC_END
