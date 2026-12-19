/*****************************************************************************
* | File      	:   EPD_1in54_V2.c
* | Author      :   Waveshare team
* | Function    :   1.54inch e-paper V2
* | Info        :
*----------------
* |	This version:   V1.0
* | Date        :   2019-06-11
* | Info        :
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documnetation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to  whom the Software is
# furished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS OR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
#
******************************************************************************/
/* 微雪 EPD_1in54_V2.c 的 WF_PARTIAL_1IN54_0，保留原始许可。
 * https://raw.githubusercontent.com/waveshareteam/e-Paper/d28b3c4cfc78eef1c6cd6e6e3013654e449d2864/RaspberryPi_JetsonNano/c/lib/e-Paper/EPD_1in54_V2.c
 * 前 153 字节发往 0x32，末 6 字节分别配置 0x3F、0x03、0x04、0x2C。 */
#ifndef WORKSHOP_EPD_WAVEFORM_H
#define WORKSHOP_EPD_WAVEFORM_H
#include <stdint.h>
static const uint8_t partial_lut[159] = {
    [1] = 0x40,
    [12] = 0x80, [13] = 0x80,
    [24] = 0x40, [25] = 0x40,
    [37] = 0x80,
    [60] = 0x0F, [67] = 0x01, [68] = 0x01,
    [144] = 0x22, [145] = 0x22, [146] = 0x22, [147] = 0x22, [148] = 0x22, [149] = 0x22, [153] = 0x02, [154] = 0x17, [155] = 0x41,
    [156] = 0xB0, [157] = 0x32, [158] = 0x28,
};

/* 仅在明确指定的实验构建中提供。来自文件头所列的 WF_Full_1IN54。
 * 不复用局刷的电压尾段，保留全刷原表 153..158。 */
#ifndef BADGE_ENABLE_CLEAN_FAST
#define BADGE_ENABLE_CLEAN_FAST 0
#endif
#if BADGE_ENABLE_CLEAN_FAST
static const uint8_t full_reference_lut[159] = {
    [0] = 0x80, 0x48, 0x40, [12] = 0x40, 0x48, 0x80,
    [24] = 0x80, 0x48, 0x40, [36] = 0x40, 0x48, 0x80,
    [60] = 10, [67] = 8, 1, 0, 8, 1, 0, 2, [74] = 10,
    [144] = 0x22, 0x22, 0x22, 0x22, 0x22, 0x22,
    [153] = 0x22, 0x17, 0x41, 0x00, 0x32, 0x20
};
enum { CLEAN_RP1 = 60 + 7 + 6 };
#endif
#endif
