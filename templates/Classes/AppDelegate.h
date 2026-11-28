#pragma once

#include "cocos.h"

class AppDelegate final : public cc::Application
{
public:
    void initRenderViewAttributes() override;
    bool applicationDidFinishLaunching() override;
    void applicationDidEnterBackground() override;
    void applicationWillEnterForeground() override;
};
