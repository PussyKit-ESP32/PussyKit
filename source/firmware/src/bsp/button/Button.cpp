/**
 * @file  Button.cpp
 * @brief Button_Class / Button_Device implementation
 */
#include "Button.hpp"
#include <Arduino.h>
#include "../../system/devlink/remote_input.h"

/* ═══════════════════════════════════════════════════════════
 *  Button_Class — single debounced button
 * ═══════════════════════════════════════════════════════════ */

Button_Class::Button_Class(uint8_t pin, uint16_t debounce_ms, bool long_press_en)
    : _pin(pin)
    , _delay(debounce_ms)
    , _long_press_en(long_press_en)
{}

void Button_Class::begin()
{
    pinMode(_pin, INPUT_PULLUP);
    delayMicroseconds(10);          // let pull-up settle
    _state = _physical_state = digitalRead(_pin);     // sync with actual level
    _has_changed = false;           // no spurious edge
    _ignore_until = 0;
}

bool Button_Class::read()
{
    if (_ignore_until > millis()) {
        // still inside debounce window — keep current state
    } else if (digitalRead(_pin) != _physical_state) {
        _ignore_until = millis() + _delay;
        _physical_state = !_physical_state;
    }
    const uint8_t bit=_pin==HAL_A?1:_pin==HAL_B?2:_pin==HAL_JOYSTICK_UP?4:_pin==HAL_JOYSTICK_DOWN?8:_pin==HAL_JOYSTICK_LEFT?16:_pin==HAL_JOYSTICK_RIGHT?32:0;
    if(_physical_state==PRESSED)pkremote::physical();
    bool combined=_physical_state==PRESSED||pkremote::button(bit,millis());
    bool next=combined?PRESSED:RELEASED;
    if(next!=_state){_state=next;_has_changed=true;}
    return _state;
}

bool Button_Class::toggled()
{
    read();
    return hasChanged();
}

bool Button_Class::hasChanged()
{
    if (_has_changed) {
        _has_changed = false;
        return true;
    }
    return false;
}

bool Button_Class::pressed()
{
    read();auto& lock=PussyKit::screenlock();
    if(lock.enabled()&&(_pin==HAL_A||_pin==HAL_B)){hasChanged();return lock.press(_pin==HAL_B);}
    if(lock.blocked()){hasChanged();return false;}
    return (_state==PRESSED&&hasChanged());
}

bool Button_Class::released()
{
    read();auto& lock=PussyKit::screenlock();
    if(lock.blocked()||(lock.enabled()&&(_pin==HAL_A||_pin==HAL_B))){hasChanged();return false;}
    return (_state==RELEASED&&hasChanged());
}

void Button_Class::tick()
{
    if (!_long_press_en) return;

    bool cur = read();
    if (cur == PRESSED) {
        if (_press_start == 0) {
            _press_start = millis();
            _long_press_detected = false;
        } else if (!_long_press_detected &&
                   (millis() - _press_start >= LONG_PRESS_MS)) {
            _long_press_detected = true;
        }
    } else {
        _press_start = 0;
        _long_press_detected = false;
    }
}

/* ═══════════════════════════════════════════════════════════
 *  Button_Device — aggregate all buttons
 * ═══════════════════════════════════════════════════════════ */

void Button_Device::begin()
{
    A.begin();
    B.begin();
    Up.begin();
    Down.begin();
    Left.begin();
    Right.begin();
}

void Button_Device::update()
{
    A.read();
    B.read();
    Up.read();
    Down.read();
    Left.read();
    Right.read();
    PussyKit::screenlock().update(millis(),A.read()==Button_Class::PRESSED,B.read()==Button_Class::PRESSED,
        Up.read()==Button_Class::PRESSED||Down.read()==Button_Class::PRESSED||Left.read()==Button_Class::PRESSED||Right.read()==Button_Class::PRESSED);
}

void Button_Device::tick()
{
    A.tick();
    B.tick();
    Up.tick();
    Down.tick();
    Left.tick();
    Right.tick();
}
