/****************************************************************************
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

#include "base/RefPtr.h"
#include "ui/UITextField.h"
#include "platform/FileUtils.h"
#include "ui/UIHelper.h"
#include "base/ccUTF8.h"
#include "2d/Camera.h"
#include <utility>

NS_CC_BEGIN

namespace ui
{

cc::IntrusivePtr<UICCTextField> UICCTextField::create()
{
    cc::IntrusivePtr ret{new UICCTextField()};
    return ret;
}

UICCTextField::UICCTextField()
    : _maxLengthEnabled(false)
    , _maxLength(0)
    , _editingBegan(false)
    , _editingEnded(false)
    , _insertText(false)
    , _deleteBackward(false)
    , _deleteForward(false)
{}

UICCTextField::~UICCTextField() {}

cc::IntrusivePtr<UICCTextField> UICCTextField::create(std::string_view placeholder, std::string_view fontName, float fontSize)
{
    cc::IntrusivePtr pRet{new UICCTextField()};

    if (pRet->initWithPlaceHolder("", fontName, fontSize))
    {

        if (!placeholder.empty())
        {
            pRet->setPlaceHolder(placeholder);
        }
        return pRet;
    }

    return nullptr;
}

void UICCTextField::onEnter()
{
    TextFieldTTF::onEnter();
    TextFieldTTF::setDelegate(this);
}

void UICCTextField::didBeginEditing()
{
    TextFieldTTF::didBeginEditing();
    setEditingBegan(true);
}

bool UICCTextField::onTextFieldInsertText(TextFieldTTF* /*pSender*/, const char* text, size_t nLen)
{
    if (nLen == 1 && strcmp(text, "\n") == 0)
    {
        return false;
    }
    setInsertText(true);
    if (_maxLengthEnabled)
    {
        if (static_cast<int>(TextFieldTTF::getCharCount()) >= _maxLength)
        {
            return true;
        }
    }

    return false;
}

bool UICCTextField::onTextFieldDeleteBackward(TextFieldTTF* /*pSender*/, const char* /*delText*/, size_t /*nLen*/)
{
    setDeleteBackward(true);
    return false;
}

void UICCTextField::controlKey(EventKeyboard::KeyCode keyCode)
{
    using Key = EventKeyboard::KeyCode;
    const auto before = getCharCount();
    TextFieldTTF::controlKey(keyCode);
    if ((keyCode == Key::KEY_DELETE || keyCode == Key::KEY_KP_DELETE) && getCharCount() < before)
        _deleteForward = true;
}

bool UICCTextField::consumeDeleteForward()
{
    return std::exchange(_deleteForward, false);
}

void UICCTextField::didEndEditing()
{
    TextFieldTTF::didEndEditing();
    setEditingEnded(true);
}

void UICCTextField::insertText(const char* text, size_t len)
{
    std::string input_text = text;

    if (strcmp(text, "\n") != 0)
    {
        if (_maxLengthEnabled)
        {
            int32_t text_count = StringUtils::getCharacterCountInUTF8String(getString());
            if (text_count >= _maxLength)
            {
                // password
                if (this->isSecureTextEntry())
                {
                    setPasswordText(getString());
                }
                return;
            }

            int32_t input_count = StringUtils::getCharacterCountInUTF8String(text);
            int32_t total       = text_count + input_count;

            if (total > _maxLength)
            {
                int32_t length = _maxLength - text_count;

                input_text = Helper::getSubStringOfUTF8String(input_text, 0, length);
                len        = input_text.length();
            }
        }
    }
    TextFieldTTF::insertText(input_text.c_str(), len);
}

void UICCTextField::setMaxLengthEnabled(bool enable)
{
    _maxLengthEnabled = enable;
}

bool UICCTextField::isMaxLengthEnabled() const
{
    return _maxLengthEnabled;
}

void UICCTextField::setMaxLength(int length)
{
    _maxLength = length;
}

int UICCTextField::getMaxLength() const
{
    return _maxLength;
}

std::size_t UICCTextField::getCharCount() const
{
    return TextFieldTTF::getCharCount();
}

void UICCTextField::setPasswordEnabled(bool enable)
{
    this->setSecureTextEntry(enable);
}

bool UICCTextField::isPasswordEnabled() const
{
    return this->isSecureTextEntry();
}

void UICCTextField::setPasswordStyleText(std::string_view styleText)
{
    this->setPasswordTextStyle(styleText);
}

void UICCTextField::setPasswordText(std::string_view text)
{
    std::string tempStr = "";
    int32_t text_count  = StringUtils::getCharacterCountInUTF8String(text);
    int32_t max         = text_count;

    if (_maxLengthEnabled)
    {
        if (text_count > _maxLength)
        {
            max = _maxLength;
        }
    }

    for (int i = 0; i < max; ++i)
    {
        tempStr.append(_passwordStyleText);
    }

    Label::setString(tempStr);
}

void UICCTextField::setEditingBegan(bool attach)
{
    _editingBegan = attach;
}

bool UICCTextField::getEditingBegan() const
{
    return _editingBegan;
}

void UICCTextField::setEditingEnded(bool detach)
{
    _editingEnded = detach;
}

bool UICCTextField::getEditingEnded() const
{
    return _editingEnded;
}

void UICCTextField::setInsertText(bool insert)
{
    _insertText = insert;
}

bool UICCTextField::getInsertText() const
{
    return _insertText;
}

void UICCTextField::setDeleteBackward(bool deleteBackward)
{
    _deleteBackward = deleteBackward;
}

bool UICCTextField::getDeleteBackward() const
{
    return _deleteBackward;
}

static const int TEXTFIELD_RENDERER_Z = (-1);

IMPLEMENT_CLASS_GUI_INFO(TextField)

TextField::TextField()
    : _textFieldRenderer(nullptr)
    , _touchWidth(0.0f)
    , _touchHeight(0.0f)
    , _useTouchArea(false)
    , _textFieldEventListener(nullptr)
    , _eventCallback(nullptr)
    , _textFieldRendererAdaptDirty(true)
    , _fontName("Thonburi")
    , _fontSize(10)
    , _fontType(FontType::SYSTEM)
{}

TextField::~TextField()
{
    _textFieldEventListener = nullptr;
}

cc::IntrusivePtr<TextField> TextField::create()
{
    cc::IntrusivePtr widget{new TextField()};
    if (widget->init())
    {
        return widget;
    }
    return nullptr;
}

cc::IntrusivePtr<TextField> TextField::create(std::string_view placeholder, std::string_view fontName, int fontSize)
{
    cc::IntrusivePtr widget{new TextField()};
    if (widget->init())
    {
        widget->setFontName(fontName);
        widget->setFontSize(fontSize);
        widget->setPlaceHolder(placeholder);
        return widget;
    }
    return nullptr;
}

bool TextField::init()
{
    if (Widget::init())
    {
        setTouchEnabled(true);
        return true;
    }
    return false;
}

void TextField::onEnter()
{
    Widget::onEnter();
    scheduleUpdate();
}

void TextField::initRenderer()
{
    cc::IntrusivePtr<UICCTextField> textFieldRenderer;
    _textFieldRenderer = (textFieldRenderer = UICCTextField::create()).get();
    addProtectedChild(_textFieldRenderer, TEXTFIELD_RENDERER_Z, -1);
}

void TextField::setTouchSize(const Vec2& size)
{
    _touchWidth  = size.width;
    _touchHeight = size.height;
}

void TextField::setTouchAreaEnabled(bool enable)
{
    _useTouchArea = enable;
}

bool TextField::hitTest(const Vec2& pt, const Camera* camera, Vec3* /*p*/) const
{
    if (false == _useTouchArea)
    {
        return Widget::hitTest(pt, camera, nullptr);
    }

    auto size = getContentSize();
    auto anch = getAnchorPoint();
    Rect rect((size.width - _touchWidth) * anch.x, (size.height - _touchHeight) * anch.y, _touchWidth, _touchHeight);
    return isScreenPointInRect(pt, camera, getWorldToNodeTransform(), rect, nullptr);
}

Vec2 TextField::getTouchSize() const
{
    return Vec2(_touchWidth, _touchHeight);
}

void TextField::setString(std::string_view text)
{
    std::string strText(text);

    if (isMaxLengthEnabled())
    {
        int max            = _textFieldRenderer->getMaxLength();
        int32_t text_count = StringUtils::getCharacterCountInUTF8String(text);
        if (text_count > max)
        {
            strText = Helper::getSubStringOfUTF8String(strText, 0, max);
        }
    }

    if (isPasswordEnabled())
    {
        _textFieldRenderer->setPasswordText(strText);
        _textFieldRenderer->setString("");
        _textFieldRenderer->insertText(strText.c_str(), strText.size());
    }
    else
    {
        _textFieldRenderer->setString(strText);
    }
    _textFieldRendererAdaptDirty = true;
    updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());
}

void TextField::setPlaceHolder(std::string_view value)
{
    _textFieldRenderer->setPlaceHolder(value);
    _textFieldRendererAdaptDirty = true;
    updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());
}

std::string_view TextField::getPlaceHolder() const
{
    return _textFieldRenderer->getPlaceHolder();
}

const Color4B& TextField::getPlaceHolderColor() const
{
    return _textFieldRenderer->getColorSpaceHolder();
}

void TextField::setPlaceHolderColor(const cc::Color3B& color)
{
    _textFieldRenderer->setColorSpaceHolder(color);
}

void TextField::setPlaceHolderColor(const cc::Color4B& color)
{
    _textFieldRenderer->setColorSpaceHolder(color);
}

const Color4B& TextField::getTextColor() const
{
    return _textFieldRenderer->getTextColor();
}

void TextField::setTextColor(const cc::Color4B& textColor)
{
    _textFieldRenderer->setTextColor(textColor);
}

void TextField::setFontSize(int size)
{
    if (_fontType == FontType::SYSTEM)
    {
        _textFieldRenderer->setSystemFontSize(size);
    }
    else if (_fontType == FontType::BMFONT)
    {
        _textFieldRenderer->setBMFontSize(size);
    }
    else
    {
        TTFConfig config = _textFieldRenderer->getTTFConfig();
        config.fontSize  = size;
        _textFieldRenderer->setTTFConfig(config);
    }
    _fontSize                    = size;
    _textFieldRendererAdaptDirty = true;
    updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());
}

int TextField::getFontSize() const
{
    return _fontSize;
}

void TextField::setFontName(std::string_view name)
{
    if (FileUtils::getInstance()->isFileExist(name))
    {
        std::string lcName{name};
        std::transform(lcName.begin(), lcName.end(), lcName.begin(), ::tolower);
        if (lcName.substr(lcName.length() - 4) == ".fnt")
        {
            _textFieldRenderer->setBMFontFilePath(name);
            _fontType = FontType::BMFONT;
        }
        else
        {
            TTFConfig config    = _textFieldRenderer->getTTFConfig();
            config.fontFilePath = name;
            config.fontSize     = _fontSize;
            _textFieldRenderer->setTTFConfig(config);
            _fontType = FontType::TTF;
        }
    }
    else
    {
        _textFieldRenderer->setSystemFontName(name);
        if (_fontType == FontType::TTF)
        {
            _textFieldRenderer->requestSystemFontRefresh();
        }
        _fontType = FontType::SYSTEM;
    }
    _fontName                    = name;
    _textFieldRendererAdaptDirty = true;
    updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());
}

std::string_view TextField::getFontName() const
{
    return _fontName;
}

void TextField::didNotSelectSelf()
{
    _textFieldRenderer->endEditing();
}

std::string_view TextField::getString() const
{
    return _textFieldRenderer->getString();
}

int TextField::getStringLength() const
{
    return static_cast<int>(_textFieldRenderer->getCharCount());
}

bool TextField::onTouchBegan(Touch* touch, Event* unusedEvent)
{
    auto keepAlive = cc::IntrusivePtr{this};
    bool pass = Widget::onTouchBegan(touch, unusedEvent);
    if (_hitted)
    {
        if (isFocusEnabled())
        {
            requestFocus();
        }

        _textFieldRenderer->beginEditing();
    }
    else
    {
        this->didNotSelectSelf();
    }
    return pass;
}

void TextField::setMaxLengthEnabled(bool enable)
{
    _textFieldRenderer->setMaxLengthEnabled(enable);
}

bool TextField::isMaxLengthEnabled() const
{
    return _textFieldRenderer->isMaxLengthEnabled();
}

void TextField::setMaxLength(int length)
{
    _textFieldRenderer->setMaxLength(length);

    setString(getString());
}

int TextField::getMaxLength() const
{
    return _textFieldRenderer->getMaxLength();
}

void TextField::setPasswordEnabled(bool enable)
{
    _textFieldRenderer->setPasswordEnabled(enable);
}

bool TextField::isPasswordEnabled() const
{
    return _textFieldRenderer->isPasswordEnabled();
}

void TextField::setPasswordStyleText(std::string_view styleText)
{
    _textFieldRenderer->setPasswordStyleText(styleText);

    setString(getString());
}

std::string_view TextField::getPasswordStyleText() const
{
    return _textFieldRenderer->getPasswordTextStyle();
}

void TextField::update(float /*dt*/)
{
    auto keepAlive = cc::IntrusivePtr{this};
    if (_textFieldRenderer->getEditingEnded())
    {
        editingEndedEvent();
        _textFieldRenderer->setEditingEnded(false);
    }

    if (_textFieldRenderer->getEditingBegan())
    {
        editingBeganEvent();
        _textFieldRenderer->setEditingBegan(false);
    }

    if (getDeleteBackward())
    {
        _textFieldRendererAdaptDirty = true;
        updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());

        deleteBackwardEvent();
        setDeleteBackward(false);
    }

    if (_textFieldRenderer->consumeDeleteForward())
    {
        _textFieldRendererAdaptDirty = true;
        updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());

        if (auto callback = _eventCallback)
            callback(this, EventType::DELETE_FORWARD);
    }

    if (getInsertText())
    {
        // we update the content size first such that when user call getContentSize() in event callback won't be wrong
        _textFieldRendererAdaptDirty = true;
        updateContentSizeWithTextureSize(_textFieldRenderer->getContentSize());

        insertTextEvent();
        setInsertText(false);
    }
}

bool TextField::isEditing() const
{
    return _textFieldRenderer->isEditing();
}

bool TextField::getInsertText() const
{
    return _textFieldRenderer->getInsertText();
}

void TextField::setInsertText(bool insertText)
{
    _textFieldRenderer->setInsertText(insertText);
}

bool TextField::getDeleteBackward() const
{
    return _textFieldRenderer->getDeleteBackward();
}

void TextField::setDeleteBackward(bool deleteBackward)
{
    _textFieldRenderer->setDeleteBackward(deleteBackward);
}

void TextField::editingBeganEvent()
{
    this->retain();
    if (auto callback = _eventCallback)
    {
        callback(this, EventType::EDITING_BEGAN);
    }
    this->release();
}

void TextField::editingEndedEvent()
{
    this->retain();
    if (auto callback = _eventCallback)
    {
        callback(this, EventType::EDITING_ENDED);
    }
    this->release();
}

void TextField::insertTextEvent()
{
    this->retain();
    if (auto callback = _eventCallback)
    {
        callback(this, EventType::INSERT_TEXT);
    }
    this->release();
}

void TextField::deleteBackwardEvent()
{
    this->retain();
    if (auto callback = _eventCallback)
    {
        callback(this, EventType::DELETE_BACKWARD);
    }
    this->release();
}

void TextField::addEventListener(const ccTextFieldCallback& callback)
{
    _eventCallback = callback;
}

void TextField::onSizeChanged()
{
    Widget::onSizeChanged();
    _textFieldRendererAdaptDirty = true;
}

void TextField::adaptRenderers()
{
    if (_textFieldRendererAdaptDirty)
    {
        textfieldRendererScaleChangedWithSize();
        _textFieldRendererAdaptDirty = false;
    }
}

void TextField::textfieldRendererScaleChangedWithSize()
{
    if (!_ignoreSize)
    {
        _textFieldRenderer->setDimensions(_contentSize.width, _contentSize.height);
    }
    _textFieldRenderer->setPosition(_contentSize.width / 2.0f, _contentSize.height / 2.0f);
}

Vec2 TextField::getAutoRenderSize()
{
    Vec2 virtualSize = _textFieldRenderer->getContentSize();
    if (!_ignoreSize)
    {
        _textFieldRenderer->setDimensions(0, 0);
        virtualSize = _textFieldRenderer->getContentSize();
        _textFieldRenderer->setDimensions(_contentSize.width, _contentSize.height);
    }

    return virtualSize;
}

Vec2 TextField::getVirtualRendererSize() const
{
    return _textFieldRenderer->getContentSize();
}

Node* TextField::getVirtualRenderer()
{
    return _textFieldRenderer;
}

std::string TextField::getDescription() const
{
    return "TextField";
}

void TextField::beginEditing()
{
    _textFieldRenderer->beginEditing();
}

void TextField::endEditing()
{
    _textFieldRenderer->endEditing();
}

cc::IntrusivePtr<Widget> TextField::createCloneInstance()
{
    return TextField::create();
}

void TextField::copySpecialProperties(Widget* widget)
{
    TextField* textField = dynamic_cast<TextField*>(widget);
    if (textField)
    {
        setString(textField->_textFieldRenderer->getString());
        setPlaceHolder(textField->getString());
        setFontSize(textField->_fontSize);
        setFontName(textField->_fontName);
        setMaxLengthEnabled(textField->isMaxLengthEnabled());
        setMaxLength(textField->getMaxLength());
        setPasswordEnabled(textField->isPasswordEnabled());
        setPasswordStyleText(textField->getPasswordStyleText());
        setInsertText(textField->getInsertText());
        setDeleteBackward(textField->getDeleteBackward());
        _eventCallback          = textField->_eventCallback;
        _textFieldEventListener = textField->_textFieldEventListener;
    }
}

void TextField::setTextAreaSize(const Vec2& size)
{
    this->setContentSize(size);
}

void TextField::setTextHorizontalAlignment(TextHAlignment alignment)
{
    _textFieldRenderer->setHorizontalAlignment(alignment);
}

TextHAlignment TextField::getTextHorizontalAlignment() const
{
    return _textFieldRenderer->getHorizontalAlignment();
}

void TextField::setTextVerticalAlignment(TextVAlignment alignment)
{
    _textFieldRenderer->setVerticalAlignment(alignment);
}

TextVAlignment TextField::getTextVerticalAlignment() const
{
    return _textFieldRenderer->getVerticalAlignment();
}

void TextField::setCursorEnabled(bool enabled)
{
    _textFieldRenderer->setCursorEnabled(enabled);
}

void TextField::setCursorChar(char cursor)
{
    _textFieldRenderer->setCursorChar(cursor);
}

void TextField::setCursorPosition(std::size_t cursorPosition)
{
    _textFieldRenderer->setCursorPosition(cursorPosition);
}

void TextField::setCursorFromPoint(const Vec2& point, const Camera* camera)
{
    _textFieldRenderer->setCursorFromPoint(point, camera);
}

}  // namespace ui

NS_CC_END
