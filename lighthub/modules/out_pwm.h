
#pragma once
#include "options.h"
#ifndef PWM_DISABLE

#include <abstractout.h>
#include <item.h>
#include "colorchannel.h"

/**
 * @brief Hardware PWM output driver (config channel type CH_PWM = 3).
 *
 * Drives PWM pins using LEDC on ESP32 and analogWrite() on other targets.
 * Supported output configurations:
 * - 1 pin  - single PWM (percent) output;
 * - 3 pins - R/G/B;
 * - 4 pins - R/G/B + white.
 * Five-pin RGBWW is recognized by getChanType() but not driven by PixelCtrl().
 *
 * JSON config (item argument array):
 * @code
 * [3, 9]
 * [3, [11, 12, 13]]
 * [3, [11, 12, 13, 14]]
 * @endcode
 *
 * On Mega2560 the hardware PWM of timers 3 and 4 is reconfigured to a
 * 4000 Hz frequency (prescaler = 2) so the white channels stay in sync
 * with the RGB ones. ESP32 uses 8-bit LEDC at 1 kHz.
 *
 * Accepts the standard colorChannel control suffixes: /set (percent or
 * color value), /HSV, /cmd ON/OFF.
 */
class out_pwm : public colorChannel {
public:

//    out_pwm():numChannels(0){};
    /// Configure pin directions and (on Mega2560) the 4000 Hz PWM timers.
    int Setup() override;
    /// Release the pins back to INPUT and mark the driver uninitialized.
    int Stop() override;

    
    /// Channel type derived from the number of configured pins (RGB/RGBW/RGBWW) or the raw item type.
    int getChanType() override;
    //int Ctrl(itemCmd cmd, char* subItem=NULL) override;
    /// Apply the command to the PWM pins (single percent or R/G/B/(W) values).
    int PixelCtrl(itemCmd cmd, char* subItem=NULL, bool show=true, bool authorized = false ) override; 

//protected:
//    short numChannels;
};
#endif
