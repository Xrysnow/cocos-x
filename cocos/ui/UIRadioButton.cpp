/****************************************************************************
Copyright (c) 2015 Neo Kim (neo.kim@neofect.com)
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
#include "ui/UIRadioButton.h"
#include <unordered_map>

NS_CC_BEGIN

namespace ui
{

IMPLEMENT_CLASS_GUI_INFO(RadioButton)

namespace
{
// A group's members can live under nested layouts or outside its subtree.
// Record actual clones instead of matching child indices (some children cannot be cloned).
using RadioCopies = std::unordered_map<RadioButton*, cc::IntrusivePtr<RadioButton>>;
struct GroupCloneScope
{
    inline static thread_local GroupCloneScope* current = nullptr;
    GroupCloneScope* previous = current;
    RadioButtonGroup* source;
    RadioCopies& copies;

    GroupCloneScope(RadioButtonGroup* group, RadioCopies& result) : source(group), copies(result) { current = this; }
    ~GroupCloneScope() { current = previous; }
};
}  // namespace

RadioButton::RadioButton() : _radioButtonEventCallback(nullptr), _group(nullptr) {}

RadioButton::~RadioButton()
{
    _radioButtonEventCallback = nullptr;
    _group                    = nullptr;
}

cc::IntrusivePtr<RadioButton> RadioButton::create()
{
    cc::IntrusivePtr widget{new RadioButton()};
    if (widget->init())
    {
        return widget;
    }
    return nullptr;
}

cc::IntrusivePtr<RadioButton> RadioButton::create(std::string_view backGround,
                                 std::string_view backGroundSelected,
                                 std::string_view cross,
                                 std::string_view backGroundDisabled,
                                 std::string_view frontCrossDisabled,
                                 TextureResType texType)
{
    cc::IntrusivePtr pWidget{new RadioButton()};
    if (pWidget->init(backGround, backGroundSelected, cross, backGroundDisabled, frontCrossDisabled, texType))
    {
        return pWidget;
    }
    return nullptr;
}

cc::IntrusivePtr<RadioButton> RadioButton::create(std::string_view backGround, std::string_view cross, TextureResType texType)
{
    cc::IntrusivePtr pWidget{new RadioButton()};
    if (pWidget->init(backGround, "", cross, "", "", texType))
    {
        return pWidget;
    }
    return nullptr;
}

void RadioButton::dispatchSelectChangedEvent(bool selected)
{
    EventType eventType = (selected ? EventType::SELECTED : EventType::UNSELECTED);
    this->retain();
    if (auto callback = _radioButtonEventCallback)
    {
        callback(this, eventType);
    }

    if (selected && _group != nullptr)
    {
        _group->onChangedRadioButtonSelect(this);
    }
    this->release();
}

void RadioButton::addEventListener(const ccRadioButtonCallback& callback)
{
    _radioButtonEventCallback = callback;
}

void RadioButton::releaseUpEvent()
{
    auto keepAlive = cc::IntrusivePtr{this};
    Widget::releaseUpEvent();

    if (!_isSelected)
    {
        setSelected(true);
        dispatchSelectChangedEvent(true);
    }
}

std::string RadioButton::getDescription() const
{
    return "RadioButton";
}

cc::IntrusivePtr<Widget> RadioButton::createCloneInstance()
{
    return RadioButton::create();
}

void RadioButton::copySpecialProperties(Widget* widget)
{
    RadioButton* radioButton = dynamic_cast<RadioButton*>(widget);
    if (radioButton)
    {
        AbstractCheckButton::copySpecialProperties(widget);
        _radioButtonEventCallback = radioButton->_radioButtonEventCallback;
        // A standalone clone is not a member of the source button's group.
        _group                    = nullptr;
        for (auto* scope = GroupCloneScope::current; scope; scope = scope->previous)
        {
            if (scope->source == radioButton->_group)
            {
                scope->copies[radioButton] = this;
                break;
            }
        }
    }
}

RadioButtonGroup::RadioButtonGroup()
    : _radioButtonGroupEventCallback(nullptr), _selectedRadioButton(nullptr), _allowedNoSelection(false)
{}

RadioButtonGroup::~RadioButtonGroup()
{
    _radioButtonGroupEventCallback = nullptr;
    _selectedRadioButton           = nullptr;
    for (auto* radioButton : _radioButtons)
    {
        if (radioButton->_group == this)
            radioButton->_group = nullptr;
    }
    _radioButtons.clear();
}

cc::IntrusivePtr<RadioButtonGroup> RadioButtonGroup::create()
{
    cc::IntrusivePtr widget{new RadioButtonGroup()};
    if (widget->init())
    {
        return widget;
    }
    return nullptr;
}

void RadioButtonGroup::addEventListener(const ccRadioButtonGroupCallback& callback)
{
    _radioButtonGroupEventCallback = callback;
}

void RadioButtonGroup::addRadioButton(RadioButton* radioButton)
{
    if (radioButton != nullptr)
    {
        CCASSERT(!radioButton->_group, "It already belongs to a group!");
        radioButton->_group = this;
        _radioButtons.pushBack(radioButton);

        if (!_allowedNoSelection && _selectedRadioButton == nullptr)
        {
            setSelectedButtonWithoutEvent(radioButton);
        }
    }
}

void RadioButtonGroup::removeRadioButton(RadioButton* radioButton)
{
    auto keepAlive = cc::IntrusivePtr{this};
    ssize_t index = _radioButtons.getIndex(radioButton);
    if (index == CC_INVALID_INDEX)
    {
        CCLOGERROR("The radio button does not belong to this group!");
        return;
    }

    if (radioButton != nullptr)
    {
        auto buttonAlive = cc::IntrusivePtr{radioButton};
        radioButton->_group = nullptr;
        // Erase before notifying: the callback may mutate the group again.
        _radioButtons.erase(index);
        if (radioButton == _selectedRadioButton)
        {
            deselect();
        }

        if (!_allowedNoSelection && _selectedRadioButton == nullptr && !_radioButtons.empty())
        {
            setSelectedButtonWithoutEvent(0);
        }
    }
}

void RadioButtonGroup::removeAllRadioButtons()
{
    auto keepAlive = cc::IntrusivePtr{this};
    while (!_radioButtons.empty())
    {
        removeRadioButton(_radioButtons.at(0));
    }
}

ssize_t RadioButtonGroup::getNumberOfRadioButtons() const
{
    return _radioButtons.size();
}

RadioButton* RadioButtonGroup::getRadioButtonByIndex(int index) const
{
    if (index >= _radioButtons.size())
    {
        CCLOGERROR("Out of array index! length=%d, requestedIndex=%d", (int)_radioButtons.size(), index);
        return nullptr;
    }
    return _radioButtons.at(index);
}

void RadioButtonGroup::deselect()
{
    auto keepAlive = cc::IntrusivePtr{this};
    auto selected = cc::IntrusivePtr{_selectedRadioButton};
    // Publish the empty selection before a callback can select/deselect again.
    _selectedRadioButton = nullptr;
    if (selected)
    {
        selected->setSelected(false);
        selected->dispatchSelectChangedEvent(false);
    }
}

int RadioButtonGroup::getSelectedButtonIndex() const
{
    return (int)_radioButtons.getIndex(_selectedRadioButton);
}

void RadioButtonGroup::setSelectedButton(int index)
{
    CCASSERT(index < _radioButtons.size(), "Out of array index!");
    setSelectedButton(_radioButtons.at(index));
}

void RadioButtonGroup::setSelectedButton(RadioButton* radioButton)
{
    auto keepAlive = cc::IntrusivePtr{this};
    setSelectedButtonWithoutEvent(radioButton);
    onChangedRadioButtonSelect(_selectedRadioButton);
}

void RadioButtonGroup::setSelectedButtonWithoutEvent(int index)
{
    setSelectedButtonWithoutEvent(_radioButtons.at(index));
}

void RadioButtonGroup::setSelectedButtonWithoutEvent(RadioButton* radioButton)
{
    auto keepAlive = cc::IntrusivePtr{this};
    if (!_allowedNoSelection && radioButton == nullptr)
    {
        return;
    }
    if (_selectedRadioButton == radioButton)
    {
        return;
    }
    if (radioButton != nullptr && !_radioButtons.contains(radioButton))
    {
        CCLOGERROR("The radio button does not belong to this group!");
        return;
    }

    auto buttonAlive = cc::IntrusivePtr{radioButton};
    deselect();
    // A deselection callback can select another button or remove the requested one.
    if (_selectedRadioButton != nullptr || (radioButton && !_radioButtons.contains(radioButton)))
        return;
    _selectedRadioButton = radioButton;
    if (_selectedRadioButton != nullptr)
    {
        _selectedRadioButton->setSelected(true);
    }
}

std::string RadioButtonGroup::getDescription() const
{
    return "RadioButtonGroup";
}

void RadioButtonGroup::setAllowedNoSelection(bool allowedNoSelection)
{
    _allowedNoSelection = allowedNoSelection;
    if (!_allowedNoSelection && _selectedRadioButton == nullptr)
    {
        if (!_radioButtons.empty())
        {
            setSelectedButton(_radioButtons.at(0));
        }
    }
}

bool RadioButtonGroup::isAllowedNoSelection() const
{
    return _allowedNoSelection;
}

cc::IntrusivePtr<Widget> RadioButtonGroup::createCloneInstance()
{
    return RadioButtonGroup::create();
}

void RadioButtonGroup::copyClonedWidgetChildren(Widget* model)
{
    auto* source = static_cast<RadioButtonGroup*>(model);
    RadioCopies copies;
    {
        GroupCloneScope scope(source, copies);
        Widget::copyClonedWidgetChildren(model);
    }
    _allowedNoSelection = source->_allowedNoSelection;
    for (auto* original : source->_radioButtons)
    {
        auto& button = copies[original];
        if (!button)
        {
            auto detached = original->clone();
            button = dynamic_cast<RadioButton*>(detached.get());
        }
        if (!button)
            continue;
        button->_group = this;
        _radioButtons.pushBack(button.get());
        if (original == source->_selectedRadioButton)
            _selectedRadioButton = button.get();
    }
    _radioButtonGroupEventCallback = source->_radioButtonGroupEventCallback;
}

void RadioButtonGroup::onChangedRadioButtonSelect(RadioButton* radioButton)
{
    auto keepAlive = cc::IntrusivePtr{this};
    auto buttonAlive = cc::IntrusivePtr{radioButton};
    if (radioButton && !_radioButtons.contains(radioButton))
        return;
    if (_selectedRadioButton != radioButton)
    {
        deselect();
        if (_selectedRadioButton != nullptr || (radioButton && !_radioButtons.contains(radioButton)))
            return;
        _selectedRadioButton = radioButton;
    }

    this->retain();
    if (auto callback = _radioButtonGroupEventCallback)
    {
        int index = (int)_radioButtons.getIndex(radioButton);
        auto selectedAlive = cc::IntrusivePtr{_selectedRadioButton};
        callback(selectedAlive.get(), index, EventType::SELECT_CHANGED);
    }
    this->release();
}

}  // namespace ui

NS_CC_END
