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

#ifndef __CC_RAY_H_
#define __CC_RAY_H_

#include <optional>
#include "math/Math.h"
#include "3d/AABB.h"
#include "3d/OBB.h"
#include "3d/Plane.h"

NS_CC_BEGIN

/**
 * @addtogroup _3d
 * @{
 */

/**
 * @brief Ray is a line with one end. usually use it to check intersects with some object,such as Plane, OBB, AABB
 * @js NA
 **/
class CC_DLL Ray
{
public:
    /**
     * Constructor.
     *
     * @lua new
     */
    Ray();

    /**
     * Constructor.
     * @lua NA
     */
    Ray(const Ray& ray);

    /**
     * Constructs a new ray initialized to the specified values.
     *
     * @param origin The ray's origin.
     * @param direction The ray's direction.
     * @lua new
     */
    Ray(const Vec3& origin, const Vec3& direction);

    /**
     * Destructor.
     * @lua NA
     */
    ~Ray();

    bool intersects(const AABB& box) const { return intersectDistance(box).has_value(); }
    bool intersects(const OBB& box) const { return intersectDistance(box).has_value(); }

    /** Nearest forward distance, zero on or inside the box, empty on a miss. */
    std::optional<float> intersectDistance(const AABB& box) const;
    /** Nearest forward distance, zero on or inside the box, empty on a miss. */
    std::optional<float> intersectDistance(const OBB& box) const;

    float dist(const Plane& plane) const;
    Vec3 intersects(const Plane& plane) const;

    /**
     * Sets this ray to the specified values.
     *
     * @param origin The ray's origin.
     * @param direction The ray's direction.
     */
    void set(const Vec3& origin, const Vec3& direction);

    /**
     * Transforms this ray by the given transformation matrix.
     *
     * @param matrix The transformation matrix to transform by.
     */
    void transform(const Mat4& matrix);

    /** Gets the ray origin position. */
    const Vec3& getOrigin() const { return _origin; }

    /** Gets the normalized ray direction. */
    const Vec3& getDirection() const { return _direction; }

private:
    Vec3 _origin;     // The ray origin position.
    Vec3 _direction;  // The ray direction vector.
};

// end of 3d group
/// @}

NS_CC_END

#endif
