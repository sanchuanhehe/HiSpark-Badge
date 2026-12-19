/**
 * @file
 * @brief 由 tools/card_image.py 从 main/card.json 生成的只读名片。
 * @ingroup application
 * @note 固件与主机共用生成器。修改 JSON 后重新生成，勿编辑构建目录中的 card_data.c。
 */
#ifndef WORKSHOP_CARD_H
#define WORKSHOP_CARD_H
#include <stdint.h>
extern const uint8_t badge_pixels[5000]; /**< 200×200，逐行 MSB 优先，白为 1，保持预览方向。 */
extern const char badge_name[];         /**< 昵称，UTF-8。 */
extern const char badge_tag[];          /**< 短代号。 */
extern const char badge_topic[];        /**< 交流话题。 */
extern const char *const badge_icon[7]; /**< 七行二进制字符串，图标中的字符 1 表示涂黑。 */
#endif
