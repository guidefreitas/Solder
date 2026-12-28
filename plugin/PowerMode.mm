#include <juce_core/juce_core.h>
#import <Foundation/Foundation.h>
#include "Quality.h"

bool inLowPowerMode()
{
    if (@available (macOS 12.0, *)) return [[NSProcessInfo processInfo] isLowPowerModeEnabled];
    return false;
}
