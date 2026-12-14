/**
  ******************************************************************************
  * @file    yolox_ort115_data_params.h
  * @author  AST Embedded Analytics Research Platform
  * @date    Mon Dec 14 16:10:52 2026
  * @brief   AI Tool Automatic Code Generator for Embedded NN computing
  ******************************************************************************
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  ******************************************************************************
  */

#ifndef YOLOX_ORT115_DATA_PARAMS_H
#define YOLOX_ORT115_DATA_PARAMS_H
#pragma once

#include "ai_platform.h"

/*
#define AI_YOLOX_ORT115_DATA_WEIGHTS_PARAMS \
  (AI_HANDLE_PTR(&ai_yolox_ort115_data_weights_params[1]))
*/

#define AI_YOLOX_ORT115_DATA_CONFIG               (NULL)


#define AI_YOLOX_ORT115_DATA_ACTIVATIONS_SIZES \
  { 204800, }
#define AI_YOLOX_ORT115_DATA_ACTIVATIONS_SIZE     (204800)
#define AI_YOLOX_ORT115_DATA_ACTIVATIONS_COUNT    (1)
#define AI_YOLOX_ORT115_DATA_ACTIVATION_1_SIZE    (204800)



#define AI_YOLOX_ORT115_DATA_WEIGHTS_SIZES \
  { 928316, }
#define AI_YOLOX_ORT115_DATA_WEIGHTS_SIZE         (928316)
#define AI_YOLOX_ORT115_DATA_WEIGHTS_COUNT        (1)
#define AI_YOLOX_ORT115_DATA_WEIGHT_1_SIZE        (928316)



#define AI_YOLOX_ORT115_DATA_ACTIVATIONS_TABLE_GET() \
  (&g_yolox_ort115_activations_table[1])

extern ai_handle g_yolox_ort115_activations_table[1 + 2];



#define AI_YOLOX_ORT115_DATA_WEIGHTS_TABLE_GET() \
  (&g_yolox_ort115_weights_table[1])

extern ai_handle g_yolox_ort115_weights_table[1 + 2];


#endif    /* YOLOX_ORT115_DATA_PARAMS_H */
