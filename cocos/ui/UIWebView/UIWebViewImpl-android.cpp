/****************************************************************************
 Copyright (c) 2014-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 Copyright (c) 2021-2022 Bytedance Inc.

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
#include "ui/UIWebView/UIWebViewImpl-android.h"

#include <cctype>
#include <unordered_map>
#include <stdlib.h>
#include <string>
#include "platform/android/jni/JniHelper.h"

#include "ui/UIWebView/UIWebView.h"
#include "platform/RenderView.h"
#include "base/Director.h"
#include "base/RefPtr.h"
#include "platform/FileUtils.h"
#include "ui/UIHelper.h"
#include <string_view>

static const char* className = "org.cocos.lib.WebViewHelper";

#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, "", __VA_ARGS__)

static constexpr std::string_view s_assetsBaseUrl = "file:///android_asset/"sv;
static constexpr std::string_view s_sdRootBaseUrl  = "file://"sv;

static std::string getFixedBaseUrl(std::string_view baseUrl)
{
    // A URL may include a document name, query or fragment. Only plain paths
    // and legacy file:// directories need a trailing slash.
    constexpr auto schemeChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+.-"sv;
    const auto colon = baseUrl.find_first_not_of(schemeChars);
    std::string fixedBaseUrl;
    if (baseUrl.starts_with(s_sdRootBaseUrl) && baseUrl.find_first_of("?#") == std::string_view::npos)
        fixedBaseUrl = baseUrl;
    else if (colon != std::string_view::npos && colon > 0 && baseUrl[colon] == ':' &&
             std::isalpha(static_cast<unsigned char>(baseUrl.front())))
        return std::string(baseUrl);
    else
    {
        fixedBaseUrl = baseUrl.starts_with('/') ? s_sdRootBaseUrl : s_assetsBaseUrl;
        constexpr auto assetsPrefix = "assets/"sv;
        if (baseUrl.starts_with(assetsPrefix))
            baseUrl.remove_prefix(assetsPrefix.size());
        fixedBaseUrl.append(baseUrl);
    }

    if (fixedBaseUrl.back() != '/')
        fixedBaseUrl.push_back('/');
    return fixedBaseUrl;
}

extern "C" {
/*
 * Class:     org_cocos_lib_WebViewHelper
 * Method:    shouldStartLoading
 * Signature: (ILjava/lang/String;)Z
 */
JNIEXPORT jboolean JNICALL Java_org_cocos_lib_WebViewHelper_shouldStartLoading(JNIEnv* env,
                                                                                          jclass,
                                                                                          jint index,
                                                                                          jstring jurl)
{
    auto charUrl    = env->GetStringUTFChars(jurl, NULL);
    std::string url = charUrl;
    env->ReleaseStringUTFChars(jurl, charUrl);
    return cc::ui::WebViewImpl::shouldStartLoading(index, url);
}

/*
 * Class:     org_cocos_lib_WebViewHelper
 * Method:    didFinishLoading
 * Signature: (ILjava/lang/String;)V
 */
JNIEXPORT void JNICALL Java_org_cocos_lib_WebViewHelper_didFinishLoading(JNIEnv* env,
                                                                                    jclass,
                                                                                    jint index,
                                                                                    jstring jurl)
{
    // LOGD("didFinishLoading");
    auto charUrl    = env->GetStringUTFChars(jurl, NULL);
    std::string url = charUrl;
    env->ReleaseStringUTFChars(jurl, charUrl);
    cc::ui::WebViewImpl::didFinishLoading(index, url);
}

/*
 * Class:     org_cocos_lib_WebViewHelper
 * Method:    didFailLoading
 * Signature: (ILjava/lang/String;)V
 */
JNIEXPORT void JNICALL Java_org_cocos_lib_WebViewHelper_didFailLoading(JNIEnv* env,
                                                                                  jclass,
                                                                                  jint index,
                                                                                  jstring jurl)
{
    // LOGD("didFailLoading");
    auto charUrl    = env->GetStringUTFChars(jurl, NULL);
    std::string url = charUrl;
    env->ReleaseStringUTFChars(jurl, charUrl);
    cc::ui::WebViewImpl::didFailLoading(index, url);
}

/*
 * Class:     org_cocos_lib_WebViewHelper
 * Method:    onJsCallback
 * Signature: (ILjava/lang/String;)V
 */
JNIEXPORT void JNICALL Java_org_cocos_lib_WebViewHelper_onJsCallback(JNIEnv* env,
                                                                                jclass,
                                                                                jint index,
                                                                                jstring jmessage)
{
    // LOGD("jsCallback");
    auto charMessage    = env->GetStringUTFChars(jmessage, NULL);
    std::string message = charMessage;
    env->ReleaseStringUTFChars(jmessage, charMessage);
    cc::ui::WebViewImpl::onJsCallback(index, message);
}
}

namespace
{

int createWebViewJNI()
{
    cc::JniMethodInfo t;
    if (cc::JniHelper::getStaticMethodInfo(t, className, "createWebView", "()I"))
    {
        // LOGD("error: %s,%d",__func__,__LINE__);
        jint viewTag = t.env->CallStaticIntMethod(t.classID, t.methodID);
        t.env->DeleteLocalRef(t.classID);
        return viewTag;
    }
    return -1;
}

std::string getUrlStringByFileName(std::string_view fileName)
{
    // LOGD("error: %s,%d",__func__,__LINE__);
    std::string urlString(fileName);
    if (urlString.empty())
        return urlString;

    if (urlString[0] == '/')
        urlString.insert(urlString.begin(), s_sdRootBaseUrl.begin(), s_sdRootBaseUrl.end());
    else if (urlString.starts_with("assets/"sv))
        urlString.replace(0, sizeof("assets/") - 1, s_assetsBaseUrl);
    else
        urlString.insert(urlString.begin(), s_assetsBaseUrl.begin(), s_assetsBaseUrl.end());

    return urlString;
}
}  // namespace

NS_CC_BEGIN

namespace ui
{

static std::unordered_map<int, cc::ui::WebViewImpl*> s_WebViewImpls;

WebViewImpl::WebViewImpl(WebView* webView) : _viewTag(-1), _webView(webView)
{
    _viewTag                 = createWebViewJNI();
    if (_viewTag >= 0)
        s_WebViewImpls[_viewTag] = this;
}

WebViewImpl::~WebViewImpl()
{
    s_WebViewImpls.erase(_viewTag);
    if (_viewTag >= 0)
        JniHelper::callStaticVoidMethod(className, "removeWebView", _viewTag);
}

void WebViewImpl::loadData(const Data& data,
                           std::string_view MIMEType,
                           std::string_view encoding,
                           std::string_view baseURL)
{
    std::string dataString(reinterpret_cast<char*>(data.getBytes()), static_cast<unsigned int>(data.getSize()));
    JniHelper::callStaticVoidMethod(className, "loadData", _viewTag, dataString, MIMEType, encoding,
                                    baseURL);
}

void WebViewImpl::loadHTMLString(std::string_view string, std::string_view baseURL)
{
    JniHelper::callStaticVoidMethod(className, "loadHTMLString", _viewTag, string, getFixedBaseUrl(baseURL));
}

void WebViewImpl::loadURL(std::string_view url)
{
    this->loadURL(url, false);
}

void WebViewImpl::loadURL(std::string_view url, bool cleanCachedData)
{
    JniHelper::callStaticVoidMethod(className, "loadUrl", _viewTag, url, cleanCachedData);
}

void WebViewImpl::loadFile(std::string_view fileName)
{
    auto fullPath = getUrlStringByFileName(fileName);
    JniHelper::callStaticVoidMethod(className, "loadFile", _viewTag, fullPath);
}

void WebViewImpl::stopLoading()
{
    JniHelper::callStaticVoidMethod(className, "stopLoading", _viewTag);
}

void WebViewImpl::reload()
{
    JniHelper::callStaticVoidMethod(className, "reload", _viewTag);
}

bool WebViewImpl::canGoBack()
{
    return JniHelper::callStaticBooleanMethod(className, "canGoBack", _viewTag);
}

bool WebViewImpl::canGoForward()
{
    return JniHelper::callStaticBooleanMethod(className, "canGoForward", _viewTag);
}

void WebViewImpl::goBack()
{
    JniHelper::callStaticVoidMethod(className, "goBack", _viewTag);
}

void WebViewImpl::goForward()
{
    JniHelper::callStaticVoidMethod(className, "goForward", _viewTag);
}

void WebViewImpl::setJavascriptInterfaceScheme(std::string_view scheme)
{
    JniHelper::callStaticVoidMethod(className, "setJavascriptInterfaceScheme", _viewTag, scheme);
}

void WebViewImpl::evaluateJS(std::string_view js)
{
    JniHelper::callStaticVoidMethod(className, "evaluateJS", _viewTag, js);
}

void WebViewImpl::setScalesPageToFit(const bool scalesPageToFit)
{
    JniHelper::callStaticVoidMethod(className, "setScalesPageToFit", _viewTag, scalesPageToFit);
}

bool WebViewImpl::shouldStartLoading(const int viewTag, std::string_view url)
{
    auto it        = s_WebViewImpls.find(viewTag);
    if (it != s_WebViewImpls.end())
    {
        cc::IntrusivePtr<WebView> webView(it->second->_webView);
        auto callback = webView->getOnShouldStartLoading();
        return callback ? callback(webView.get(), url) : true;
    }
    // A late query for a removed native view must not authorize navigation.
    return false;
}

void WebViewImpl::didFinishLoading(const int viewTag, std::string_view url)
{
    auto it = s_WebViewImpls.find(viewTag);
    if (it != s_WebViewImpls.end())
    {
        cc::IntrusivePtr<WebView> webView(it->second->_webView);
        auto callback = webView->getOnDidFinishLoading();
        if (callback)
            callback(webView.get(), url);
    }
}

void WebViewImpl::didFailLoading(const int viewTag, std::string_view url)
{
    auto it = s_WebViewImpls.find(viewTag);
    if (it != s_WebViewImpls.end())
    {
        cc::IntrusivePtr<WebView> webView(it->second->_webView);
        auto callback = webView->getOnDidFailLoading();
        if (callback)
            callback(webView.get(), url);
    }
}

void WebViewImpl::onJsCallback(const int viewTag, std::string_view message)
{
    auto it = s_WebViewImpls.find(viewTag);
    if (it != s_WebViewImpls.end())
    {
        cc::IntrusivePtr<WebView> webView(it->second->_webView);
        auto callback = webView->getOnJSCallback();
        if (callback)
            callback(webView.get(), message);
    }
}

void WebViewImpl::draw(cc::Renderer* renderer, cc::Mat4 const& transform, uint32_t flags)
{
    if (flags & cc::Node::FLAGS_TRANSFORM_DIRTY)
    {
        auto uiRect = cc::ui::Helper::convertBoundingBoxToScreen(_webView);
        JniHelper::callStaticVoidMethod(className, "setWebViewRect", _viewTag, (int)uiRect.origin.x,
                                        (int)uiRect.origin.y, (int)uiRect.size.width, (int)uiRect.size.height);
    }
}

void WebViewImpl::setVisible(bool visible)
{
    JniHelper::callStaticVoidMethod(className, "setVisible", _viewTag, visible);
}

void WebViewImpl::setOpacityWebView(const float opacity)
{
    JniHelper::callStaticVoidMethod(className, "setOpacityWebView", _viewTag, opacity);
};

float WebViewImpl::getOpacityWebView() const
{
    return JniHelper::callStaticFloatMethod(className, "getOpacityWebView", _viewTag);
};

void WebViewImpl::setBackgroundTransparent()
{
    JniHelper::callStaticVoidMethod(className, "setBackgroundTransparent", _viewTag);
};

void WebViewImpl::setBounces(bool bounces)
{
    // empty function as this was mainly a fix for iOS
}
}  // namespace ui
NS_CC_END  // namespace cc
