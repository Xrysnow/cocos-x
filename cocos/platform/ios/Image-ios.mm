/****************************************************************************
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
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
#import "platform/Image.h"
#import "platform/Common.h"
#import "platform/FileUtils.h"
#include <climits>
#include <memory>

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#include <math.h>

NS_CC_BEGIN

bool cc::Image::saveToFile(std::string_view filename, bool isToRGB)
{
    // only support for backend::PixelFormat::RGB8 or backend::PixelFormat::RGBA8 uncompressed data
    if (isCompressed() || (_pixelFormat != backend::PixelFormat::RGB8 && _pixelFormat != backend::PixelFormat::RGBA8))
    {
        CCLOG("cocos: Image: saveToFile is only support for backend::PixelFormat::RGB8 or "
              "backend::PixelFormat::RGBA8 uncompressed data for now");
        return false;
    }
    const bool saveToPNG = FileUtils::getInstance()->getFileExtension(filename) == ".png";

    int bitsPerComponent = 8;
    int bitsPerPixel     = hasAlpha() ? 32 : 24;
    if ((!saveToPNG) || isToRGB)
    {
        bitsPerPixel = 24;
    }

    int bytesPerRow  = (bitsPerPixel / 8) * _width;
    int myDataLength = bytesPerRow * _height;

    std::unique_ptr<unsigned char[]> rgb;
    unsigned char* pixels = _data;

    // The data has alpha channel, and want to save it with an RGB png file,
    // or want to save as jpg,  remove the alpha channel.
    if (hasAlpha() && bitsPerPixel == 24)
    {
        rgb.reset(new unsigned char[myDataLength]);
        pixels = rgb.get();

        for (int i = 0; i < _height; ++i)
        {
            for (int j = 0; j < _width; ++j)
            {
                pixels[(i * _width + j) * 3]     = _data[(i * _width + j) * 4];
                pixels[(i * _width + j) * 3 + 1] = _data[(i * _width + j) * 4 + 1];
                pixels[(i * _width + j) * 3 + 2] = _data[(i * _width + j) * 4 + 2];
            }
        }
    }

    // make data provider with data.
    CGBitmapInfo bitmapInfo = kCGBitmapByteOrderDefault;
    if (saveToPNG && hasAlpha() && (!isToRGB))
    {
        bitmapInfo |= kCGImageAlphaLast;
    }
    CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, pixels, myDataLength, nullptr);
    if (!provider)
        return false;
    CGColorSpaceRef colorSpaceRef = CGColorSpaceCreateDeviceRGB();
    if (!colorSpaceRef)
    {
        CGDataProviderRelease(provider);
        return false;
    }
    CGImageRef iref = CGImageCreate(_width, _height, bitsPerComponent, bitsPerPixel, bytesPerRow, colorSpaceRef,
                                    bitmapInfo, provider, nullptr, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(colorSpaceRef);
    CGDataProviderRelease(provider);
    if (!iref)
        return false;

    @autoreleasepool
    {
        UIImage* image = [UIImage imageWithCGImage:iref];
        CGImageRelease(iref);
        if (!image)
            return false;
        NSData* data = saveToPNG ? UIImagePNGRepresentation(image) : UIImageJPEGRepresentation(image, 1.0f);
        if (!data.length || data.length > INT_MAX)
            return false;

        auto outStream = FileUtils::getInstance()->openFileStream(filename, FileStream::Mode::WRITE);
        if (!outStream)
            return false;
        const bool written = outStream->write(data.bytes, static_cast<unsigned int>(data.length)) == static_cast<int>(data.length);
        return outStream->close() == 0 && written;
    }
}

NS_CC_END
