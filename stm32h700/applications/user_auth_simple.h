/**
 * =========================================================================
 *  简化版用户认证模块 - 单文件实现
 * =========================================================================
 *  将所有功能集成到一个头文件中
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 * =========================================================================
 */

#ifndef __USER_AUTH_SIMPLE_H__
#define __USER_AUTH_SIMPLE_H__

#include <rtthread.h>
#include "app_nfc.h"
#include "app_fingerprint.h"

/* NFC数据块定义 */
#define NFC_BLOCK_USER_ID           4       /* 指纹ID */
#define NFC_BLOCK_USER_NAME         5       /* 用户姓名 */

/* 权限定义 */
#define USER_PERMISSION_ADMIN       0xFF
#define USER_PERMISSION_NORMAL      0x01
#define USER_PERMISSION_GUEST       0x00

/* 用户信息结构（简化版） */
typedef struct {
    rt_uint8_t fingerprint_id;              /* 指纹ID */
    char name[16];                          /* 用户姓名 */
    rt_uint8_t permission;                  /* 权限级别 */
} simple_user_info_t;

/* 认证结果枚举 */
typedef enum {
    AUTH_OK = 0,                            /* 成功 */
    AUTH_FAIL_NFC,                          /* NFC失败 */
    AUTH_FAIL_FP,                           /* 指纹失败 */
    AUTH_FAIL_MISMATCH,                     /* ID不匹配 */
    AUTH_FAIL_FACE_UNKNOWN                  /* 人脸未识别 */
} auth_result_t;

/**
 * @brief 用户注册（简化版）
 * @param fp_id 指纹ID
 * @param name 用户姓名
 * @return RT_EOK: 成功, -RT_ERROR: 失败
 */
rt_err_t simple_user_register(rt_uint8_t fp_id, const char *name);

/**
 * @brief 用户验证（简化版）
 * @param result_id 验证成功的指纹ID（输出）
 * @return auth_result_t 验证结果
 */
auth_result_t simple_user_verify(rt_uint8_t *result_id);

/**
 * @brief 删除用户（简化版）
 * @param fp_id 指纹ID
 * @return RT_EOK: 成功, -RT_ERROR: 失败
 */
rt_err_t simple_user_delete(rt_uint8_t fp_id);

/**
 * @brief 人脸识别认证
 * @param face_name K230识别到的人脸名字（如"cp"、"jj"、"eason"）
 * @param result_id 验证成功的用户ID（输出）
 * @return auth_result_t 验证结果
 */
auth_result_t simple_face_verify(const char *face_name, rt_uint8_t *result_id);

#endif /* __USER_AUTH_SIMPLE_H__ */
