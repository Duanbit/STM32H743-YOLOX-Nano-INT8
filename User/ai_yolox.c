#include "ai_yolox.h"
#include "yolox_ort115.h"
#include "yolox_ort115_data.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

/* X-CUBE-AI model geometry */
#define AI_IN_W      160
#define AI_IN_H      160
#define AI_IN_C      3
#define AI_IN_SIZE   (AI_IN_W * AI_IN_H * AI_IN_C)
#define AI_OUT_ROWS  525
#define AI_OUT_COLS  85
#define AI_OUT_SIZE  (AI_OUT_ROWS * AI_OUT_COLS)

#define CAM_W        160
#define CAM_H        120
#define CAM_PAD_Y    20          /* model 160x160: camera 120 high, pad 20 top/bottom */

#define OUT_SCALE    (0.022292116656899452f)
#define OUT_ZP       (-22)
#define SCORE_THRES  0.10f
#define NMS_IOU      0.45f
#define MAX_CAND     64

AI_ALIGNED(32) static uint8_t s_ai_activations[AI_YOLOX_ORT115_DATA_ACTIVATIONS_SIZE];

static ai_handle s_network = AI_HANDLE_NULL;
static ai_buffer *s_in = NULL;
static ai_buffer *s_out = NULL;
static int8_t *s_in_data = NULL;
static int8_t *s_out_data = NULL;
static int s_inited = 0;

/* COCO class names */
static const char *s_coco_names[80] = {
    "person","bicycle","car","motorcycle","airplane","bus","train","truck","boat","traffic light",
    "fire hydrant","stop sign","parking meter","bench","bird","cat","dog","horse","sheep","cow",
    "elephant","bear","zebra","giraffe","backpack","umbrella","handbag","tie","suitcase","frisbee",
    "skis","snowboard","sports ball","kite","baseball bat","baseball glove","skateboard","surfboard","tennis racket","bottle",
    "wine glass","cup","fork","knife","spoon","bowl","banana","apple","sandwich","orange",
    "broccoli","carrot","hot dog","pizza","donut","cake","chair","couch","potted plant","bed",
    "dining table","toilet","tv","laptop","mouse","remote","keyboard","cell phone","microwave","oven",
    "toaster","sink","refrigerator","book","clock","vase","scissors","teddy bear","hair drier","toothbrush"
};


const char *ai_yolox_class_name(int cls)
{
    if (cls < 0 || cls >= 80) return "?";
    return s_coco_names[cls];
}

int ai_yolox_init(void)
{
    ai_error err;
    const ai_handle activations[] = { AI_HANDLE_PTR(s_ai_activations) };
    const ai_handle weights[]     = { AI_HANDLE_PTR(s_yolox_ort115_weights_array_u64) };

    if (s_inited) return 0;

    __HAL_RCC_CRC_CLK_ENABLE();

    err = ai_yolox_ort115_create_and_init(&s_network, activations, weights);
    if (err.type != AI_ERROR_NONE)
    {
        printf("AI create failed: type=%d code=%d\r\n", (int)err.type, (int)err.code);
        return -1;
    }

    s_in  = ai_yolox_ort115_inputs_get(s_network, NULL);
    s_out = ai_yolox_ort115_outputs_get(s_network, NULL);
    if (!s_in || !s_out)
    {
        printf("AI input/output buffer get failed\r\n");
        return -1;
    }

    s_in_data  = (int8_t *)s_in[0].data;
    s_out_data = (int8_t *)s_out[0].data;
    if (!s_in_data || !s_out_data)
    {
        printf("AI input/output pointer NULL\r\n");
        return -1;
    }

    s_inited = 1;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    printf("AI model created: %s\r\n", AI_YOLOX_ORT115_MODEL_NAME);
    printf("AI in ptr=%p out ptr=%p act=%p\r\n",
           (void *)s_in_data, (void *)s_out_data, (void *)s_ai_activations);
    return 0;
}

static int ai_yolox_run(void)
{
    ai_i32 n;
    n = ai_yolox_ort115_run(s_network, s_in, s_out);
    return (n > 0) ? 0 : -1;
}

static float det_iou(const ai_yolox_det_t *a, const ai_yolox_det_t *b)
{
    int xx0 = (a->x0 > b->x0) ? a->x0 : b->x0;
    int yy0 = (a->y0 > b->y0) ? a->y0 : b->y0;
    int xx1 = (a->x1 < b->x1) ? a->x1 : b->x1;
    int yy1 = (a->y1 < b->y1) ? a->y1 : b->y1;
    int w = xx1 - xx0;
    int h = yy1 - yy0;
    if (w <= 0 || h <= 0) return 0.0f;
    float inter = (float)(w * h);
    float area_a = (float)((a->x1 - a->x0) * (a->y1 - a->y0));
    float area_b = (float)((b->x1 - b->x0) * (b->y1 - b->y0));
    return inter / (area_a + area_b - inter + 1e-6f);
}

static void det_sort(ai_yolox_det_t *d, int n)
{
    for (int i = 1; i < n; i++)
    {
        ai_yolox_det_t key = d[i];
        int j = i - 1;
        while (j >= 0 && d[j].score < key.score)
        {
            d[j + 1] = d[j];
            j--;
        }
        d[j + 1] = key;
    }
}

int ai_yolox_detect_frame(const uint16_t *rgb565, ai_yolox_det_t *dets, int max_dets)
{
    static ai_yolox_det_t cand[MAX_CAND];
    int n_cand = 0;
    int out_n = 0;
    int idx = 0;
    int max_row = -1;
    int max_cls = -1;
    float max_obj = 0.0f;
    float max_score = 0.0f;
    uint32_t t0, t1, cycles;

    if (!rgb565 || !dets || max_dets <= 0) return 0;
    if (ai_yolox_init() != 0) return 0;

    /* Fill model input: CHW, 160x160, camera 160x120 letterboxed top/bottom.
       Mirror X to match the LCD display orientation. */
    for (int my = 0; my < AI_IN_H; my++)
    {
        for (int mx = 0; mx < AI_IN_W; mx++)
        {
            int pos = my * AI_IN_W + mx;
            int8_t *pr = &s_in_data[0 * (AI_IN_W * AI_IN_H) + pos];
            int8_t *pg = &s_in_data[1 * (AI_IN_W * AI_IN_H) + pos];
            int8_t *pb = &s_in_data[2 * (AI_IN_W * AI_IN_H) + pos];
            if (my < CAM_PAD_Y || my >= CAM_PAD_Y + CAM_H)
            {
                *pr = -128; *pg = -128; *pb = -128;
            }
            else
            {
                int cy = my - CAM_PAD_Y;
                int cx = CAM_W - 1 - mx;
                uint16_t c = rgb565[cy * CAM_W + cx];
                int r5 = (c >> 11) & 0x1F;
                int g6 = (c >> 5) & 0x3F;
                int b5 = c & 0x1F;
                int r8 = (r5 * 255 + 15) / 31;
                int g8 = (g6 * 255 + 31) / 63;
                int b8 = (b5 * 255 + 15) / 31;
                *pr = (int8_t)(r8 - 128);
                *pg = (int8_t)(g8 - 128);
                *pb = (int8_t)(b8 - 128);
            }
        }
    }


    t0 = DWT->CYCCNT;
    if (ai_yolox_run() != 0)
    {
        printf("AI run failed\r\n");
        return 0;
    }
    t1 = DWT->CYCCNT;
    cycles = t1 - t0;
    printf("AI time: cycles=%lu time=%lu.%lu ms\r\n",
           (unsigned long)cycles,
           (unsigned long)(cycles / 400000UL), (unsigned long)((cycles % 400000UL) / 400UL));


    /* Decode YOLOX head: 525 rows = 20x20 (stride8) + 10x10 (stride16) + 5x5 (stride32) */
    static const int grid_sz[3] = { 20, 10, 5 };
    static const int strides[3] = { 8, 16, 32 };

    for (int h = 0; h < 3; h++)
    {
        int gs = grid_sz[h];
        int stride = strides[h];
        for (int gy = 0; gy < gs; gy++)
        {
            for (int gx = 0; gx < gs; gx++)
            {
                const int8_t *row = &s_out_data[idx * AI_OUT_COLS];
                idx++;

                float obj = ((float)(row[4] - OUT_ZP)) * OUT_SCALE;
                if (obj < SCORE_THRES) continue;

                int best_cls = 0;
                float best_cls_score = 0.0f;
                for (int c = 0; c < 80; c++)
                {
                    float s = ((float)(row[5 + c] - OUT_ZP)) * OUT_SCALE;
                    if (s > best_cls_score)
                    {
                        best_cls_score = s;
                        best_cls = c;
                    }
                }
                float score = obj * best_cls_score;
                if (obj > max_obj) max_obj = obj;
                if (score > max_score)
                {
                    max_score = score;
                    max_row = idx - 1;
                    max_cls = best_cls;
                }
                if (score < SCORE_THRES) continue;

                float reg0 = ((float)(row[0] - OUT_ZP)) * OUT_SCALE;
                float reg1 = ((float)(row[1] - OUT_ZP)) * OUT_SCALE;
                float reg2 = ((float)(row[2] - OUT_ZP)) * OUT_SCALE;
                float reg3 = ((float)(row[3] - OUT_ZP)) * OUT_SCALE;

                float cx = (reg0 + (float)gx) * (float)stride;
                float cy = (reg1 + (float)gy) * (float)stride;
                float bw = expf(reg2) * (float)stride;
                float bh = expf(reg3) * (float)stride;

                int mx0 = (int)(cx - bw * 0.5f);
                int my0 = (int)(cy - bh * 0.5f);
                int mx1 = (int)(cx + bw * 0.5f);
                int my1 = (int)(cy + bh * 0.5f);

                /* model input -> LCD coordinates: x=2*mx, y=120+2*(my-20) */
                ai_yolox_det_t d;
                d.cls = best_cls;
                d.score = score;
                d.x0 = 2 * mx0;
                d.x1 = 2 * mx1;
                d.y0 = 120 + 2 * (my0 - CAM_PAD_Y);
                d.y1 = 120 + 2 * (my1 - CAM_PAD_Y);

                if (d.x0 < 0) d.x0 = 0;
                if (d.x1 > 319) d.x1 = 319;
                if (d.y0 < 120) d.y0 = 120;
                if (d.y1 > 359) d.y1 = 359;
                if (d.x1 <= d.x0 || d.y1 <= d.y0) continue;

                if (n_cand < MAX_CAND) cand[n_cand++] = d;
            }
        }
    }

    det_sort(cand, n_cand);

    for (int i = 0; i < n_cand && out_n < max_dets; i++)
    {
        int keep = 1;
        for (int j = 0; j < out_n; j++)
        {
            if (det_iou(&cand[i], &dets[j]) > NMS_IOU)
            {
                keep = 0;
                break;
            }
        }
        if (keep) dets[out_n++] = cand[i];
    }

    printf("MAX obj=%d%% cls=%d%% score=%d%% row=%d class=%d\r\n",
           (int)(max_obj * 100.0f), (int)(max_score / (max_obj + 1e-6f) * 100.0f),
           (int)(max_score * 100.0f), max_row, max_cls);
    printf("DET n=%d (cand=%d)\r\n", out_n, n_cand);
    for (int i = 0; i < out_n; i++)
    {
        printf("  %s score=%d%% (%d,%d)-(%d,%d)\r\n",
               s_coco_names[dets[i].cls], (int)(dets[i].score * 100.0f),
               dets[i].x0, dets[i].y0, dets[i].x1, dets[i].y1);
    }
    return out_n;
}
