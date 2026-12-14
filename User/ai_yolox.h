#ifndef __AI_YOLOX_H
#define __AI_YOLOX_H

#include "stm32h7xx_hal.h"

typedef struct
{
    int   cls;
    float score;
    int   x0;
    int   y0;
    int   x1;
    int   y1;
} ai_yolox_det_t;

int  ai_yolox_init(void);
int  ai_yolox_detect_frame(const uint16_t *rgb565, ai_yolox_det_t *dets, int max_dets);
const char *ai_yolox_class_name(int cls);

#endif
