/**
 * =========================================================================
 *  简化版用户认证模块 - 实现
 * =========================================================================
 *  将所有功能集成到一个文件中，简单易用
 * -------------------------------------------------------------------------
 *  作者：幽浮喵
 *  日期：2026-01-27
 * =========================================================================
 */

#include "user_auth_simple.h"
#include "app_mq2.h"
#include <string.h>
#include <stdlib.h>

/**
 * @brief 用户注册（简化版）
 */
rt_err_t simple_user_register(rt_uint8_t fp_id, const char *name)
{
    rt_uint8_t ret;
    rt_uint8_t data[NFC_BLOCK_SIZE];

    rt_kprintf("\n========================================\n");
    rt_kprintf("User Registration (Simple)\n");
    rt_kprintf("========================================\n");
    rt_kprintf("Fingerprint ID: %d\n", fp_id);
    rt_kprintf("User Name     : %s\n", name);
    rt_kprintf("========================================\n\n");

    /* 步骤1: 录入指纹 */
    rt_kprintf("[AUTH] Step 1/2: Enrolling fingerprint...\n");
    rt_kprintf("[AUTH] Please press your finger twice...\n");

    ret = fp_enroll_finger(fp_id);
    if (ret != FP_OK)
    {
        rt_kprintf("[AUTH] ✗ Fingerprint enrollment failed (code=%d)\n\n", ret);
        return -RT_ERROR;
    }

    rt_kprintf("[AUTH] ✓ Fingerprint enrolled!\n\n");
    rt_thread_mdelay(500);

    /* 步骤2: 写入NFC卡 */
    rt_kprintf("[AUTH] Step 2/2: Writing to NFC card...\n");
    rt_kprintf("[AUTH] Please present your NFC card...\n");

    /* 写入指纹ID（块4） */
    rt_memset(data, 0, NFC_BLOCK_SIZE);
    data[0] = fp_id;

    ret = nfc_write_block(NFC_BLOCK_USER_ID, data);
    if (ret != NFC_OK)
    {
        rt_kprintf("[AUTH] ✗ NFC write failed (block 4)\n\n");
        fp_delete_char(fp_id, 1);  /* 删除已录入的指纹 */
        return -RT_ERROR;
    }

    rt_thread_mdelay(100);

    /* 写入用户姓名（块5） */
    rt_memset(data, 0, NFC_BLOCK_SIZE);
    rt_strncpy((char *)data, name, NFC_BLOCK_SIZE - 1);

    ret = nfc_write_block(NFC_BLOCK_USER_NAME, data);
    if (ret != NFC_OK)
    {
        rt_kprintf("[AUTH] ✗ NFC write failed (block 5)\n\n");
        return -RT_ERROR;
    }

    rt_kprintf("[AUTH] ✓ NFC card written!\n\n");

    /* 打印结果 */
    rt_kprintf("========================================\n");
    rt_kprintf("Registration Successful!\n");
    rt_kprintf("========================================\n");
    rt_kprintf("User Name     : %s\n", name);
    rt_kprintf("Fingerprint ID: %d\n", fp_id);
    rt_kprintf("========================================\n\n");

    return RT_EOK;
}

/**
 * @brief 用户验证（简化版）
 */
auth_result_t simple_user_verify(rt_uint8_t *result_id)
{
    rt_uint8_t ret;
    rt_uint8_t data[NFC_BLOCK_SIZE];
    rt_uint8_t nfc_fp_id;
    fp_search_result_t fp_result;

    rt_kprintf("\n========================================\n");
    rt_kprintf("User Verification (Simple)\n");
    rt_kprintf("========================================\n\n");

    /* 步骤1: 读取NFC卡 */
    rt_kprintf("[AUTH] Step 1/2: Reading NFC card...\n");
    rt_kprintf("[AUTH] Please present your NFC card...\n");

    ret = nfc_read_block(NFC_BLOCK_USER_ID, data);
    if (ret != NFC_OK)
    {
        rt_kprintf("[AUTH] ✗ NFC read failed\n\n");

        /* 发送验证失败消息到ESP32 */
        rt_device_t esp32_uart = rt_device_find("uart5");
        if (esp32_uart != RT_NULL)
        {
            const char *msg = "VERIFY_FAIL:NFC_READ\n";
            rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
        }

        return AUTH_FAIL_NFC;
    }

    nfc_fp_id = data[0];
    rt_kprintf("[AUTH] ✓ Expected Fingerprint ID: %d\n\n", nfc_fp_id);
    rt_thread_mdelay(500);

    /* 步骤2: 验证指纹 */
    rt_kprintf("[AUTH] Step 2/2: Verifying fingerprint...\n");
    rt_kprintf("[AUTH] Please press your finger...\n");

    ret = fp_verify_finger(&fp_result);
    if (ret != FP_OK)
    {
        rt_kprintf("[AUTH] ✗ Fingerprint verification failed\n\n");

        /* 发送验证失败消息到ESP32 */
        rt_device_t esp32_uart = rt_device_find("uart5");
        if (esp32_uart != RT_NULL)
        {
            const char *msg = "VERIFY_FAIL:FINGERPRINT\n";
            rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
        }

        return AUTH_FAIL_FP;
    }

    rt_kprintf("[AUTH] ✓ Fingerprint verified (ID=%d, Score=%d)\n",
              fp_result.page_id, fp_result.match_score);

    /* 步骤3: 比对ID */
    if (nfc_fp_id != fp_result.page_id)
    {
        rt_kprintf("[AUTH] ✗ ID mismatch! Expected: %d, Got: %d\n\n",
                  nfc_fp_id, fp_result.page_id);

        /* 发送验证失败消息到ESP32 */
        rt_device_t esp32_uart = rt_device_find("uart5");
        if (esp32_uart != RT_NULL)
        {
            const char *msg = "VERIFY_FAIL:ID_MISMATCH\n";
            rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
        }

        return AUTH_FAIL_MISMATCH;
    }

    rt_kprintf("[AUTH] ✓ ID matched!\n\n");

    /* 读取用户姓名（可选） */
    ret = nfc_read_block(NFC_BLOCK_USER_NAME, data);
    if (ret == NFC_OK)
    {
        data[NFC_BLOCK_SIZE - 1] = '\0';  /* 确保字符串结束 */
        rt_kprintf("========================================\n");
        rt_kprintf("Verification Successful!\n");
        rt_kprintf("========================================\n");
        rt_kprintf("User Name     : %s\n", (char *)data);
        rt_kprintf("Fingerprint ID: %d\n", fp_result.page_id);
        rt_kprintf("Match Score   : %d\n", fp_result.match_score);
        rt_kprintf("========================================\n\n");

        /* 读取MQ2气体浓度数据 */
        mq2_data_t mq2_data;
        rt_bool_t has_mq2 = (mq2_read_data(&mq2_data) == RT_EOK);
        if (has_mq2)
        {
            rt_kprintf("[MQ2] Gas=%dppm Level=%s\n\n",
                      mq2_data.gas_ppm, mq2_get_level_string(mq2_data.level));
        }

        /* 发送验证成功消息到ESP32 (通过UART5) */
        rt_device_t esp32_uart = rt_device_find("uart5");
        if (esp32_uart != RT_NULL)
        {
            char msg[128];
            if (has_mq2)
            {
                rt_snprintf(msg, sizeof(msg), "VERIFY_OK:%d,%d,%s,%d,%s\n",
                           fp_result.page_id, fp_result.match_score, (char *)data,
                           mq2_data.gas_ppm, mq2_get_level_string(mq2_data.level));
            }
            else
            {
                rt_snprintf(msg, sizeof(msg), "VERIFY_OK:%d,%d,%s\n",
                           fp_result.page_id, fp_result.match_score, (char *)data);
            }
            rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
            rt_kprintf("[ESP32] Sent: %s", msg);
        }
    }

    /* 返回结果 */
    if (result_id != RT_NULL)
    {
        *result_id = fp_result.page_id;
    }

    return AUTH_OK;
}

/**
 * @brief 删除用户（简化版）
 */
rt_err_t simple_user_delete(rt_uint8_t fp_id)
{
    rt_uint8_t ret;
    rt_uint8_t data[NFC_BLOCK_SIZE];

    rt_kprintf("\n========================================\n");
    rt_kprintf("User Deletion (Simple)\n");
    rt_kprintf("========================================\n");
    rt_kprintf("Fingerprint ID: %d\n", fp_id);
    rt_kprintf("========================================\n\n");

    /* 删除指纹 */
    rt_kprintf("[AUTH] Deleting fingerprint...\n");
    ret = fp_delete_char(fp_id, 1);
    if (ret != FP_OK)
    {
        rt_kprintf("[AUTH] ✗ Failed to delete fingerprint\n\n");
        return -RT_ERROR;
    }
    rt_kprintf("[AUTH] ✓ Fingerprint deleted\n\n");

    /* 清除NFC卡（可选） */
    rt_kprintf("[AUTH] Clearing NFC card (optional)...\n");
    rt_kprintf("[AUTH] Please present the NFC card...\n");

    rt_memset(data, 0, NFC_BLOCK_SIZE);

    /* 清除块4和块5 */
    nfc_write_block(NFC_BLOCK_USER_ID, data);
    rt_thread_mdelay(100);
    nfc_write_block(NFC_BLOCK_USER_NAME, data);

    rt_kprintf("[AUTH] ✓ NFC card cleared\n\n");

    rt_kprintf("========================================\n");
    rt_kprintf("User Deleted Successfully!\n");
    rt_kprintf("========================================\n\n");

    return RT_EOK;
}

/* ========================================
 * MSH命令行接口（简化版）
 * ======================================== */

/**
 * @brief 注册命令
 * 用法: reg <id> <name>
 * 示例: reg 1 ZhangSan
 */
static int cmd_reg(int argc, char **argv)
{
    rt_uint8_t fp_id;

    if (argc < 3)
    {
        rt_kprintf("Usage: reg <id> <name>\n");
        rt_kprintf("Example: reg 1 ZhangSan\n");
        return -1;
    }

    fp_id = (rt_uint8_t)atoi(argv[1]);

    if (simple_user_register(fp_id, argv[2]) == RT_EOK)
    {
        rt_kprintf("✓ Registration completed!\n");
        return 0;
    }
    else
    {
        rt_kprintf("✗ Registration failed!\n");
        return -1;
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_reg, reg, Register user: reg <id> <name>);

/**
 * @brief 验证命令
 * 用法: verify
 * 示例: verify
 */
static int cmd_verify(int argc, char **argv)
{
    rt_uint8_t result_id;
    auth_result_t result;

    (void)argc;
    (void)argv;

    result = simple_user_verify(&result_id);

    if (result == AUTH_OK)
    {
        rt_kprintf("✓ Verification successful! Welcome!\n");
        return 0;
    }
    else
    {
        rt_kprintf("✗ Verification failed!\n");
        return -1;
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_verify, verify, Verify user);

/**
 * @brief 删除命令
 * 用法: del <id>
 * 示例: del 1
 */
static int cmd_del(int argc, char **argv)
{
    rt_uint8_t fp_id;

    if (argc < 2)
    {
        rt_kprintf("Usage: del <id>\n");
        rt_kprintf("Example: del 1\n");
        return -1;
    }

    fp_id = (rt_uint8_t)atoi(argv[1]);

    if (simple_user_delete(fp_id) == RT_EOK)
    {
        rt_kprintf("✓ User deleted!\n");
        return 0;
    }
    else
    {
        rt_kprintf("✗ Deletion failed!\n");
        return -1;
    }
}
MSH_CMD_EXPORT_ALIAS(cmd_del, del, Delete user: del <id>);

/**
 * @brief 帮助命令
 */
static int cmd_help_auth(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    rt_kprintf("\n========================================\n");
    rt_kprintf("User Authentication - Simple Version\n");
    rt_kprintf("========================================\n\n");

    rt_kprintf("Available Commands:\n");
    rt_kprintf("------------------\n");
    rt_kprintf("reg <id> <name>  - Register user\n");
    rt_kprintf("verify           - Verify user\n");
    rt_kprintf("del <id>         - Delete user\n");
    rt_kprintf("help_auth        - Show this help\n\n");

    rt_kprintf("Examples:\n");
    rt_kprintf("---------\n");
    rt_kprintf("reg 1 ZhangSan   - Register user with ID=1\n");
    rt_kprintf("verify           - Verify user identity\n");
    rt_kprintf("del 1            - Delete user with ID=1\n\n");

    rt_kprintf("Workflow:\n");
    rt_kprintf("---------\n");
    rt_kprintf("1. Register: reg 1 ZhangSan\n");
    rt_kprintf("2. Verify:   verify\n");
    rt_kprintf("3. Delete:   del 1\n\n");

    rt_kprintf("========================================\n\n");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_help_auth, help_auth, Show authentication help);

/**
 * @brief 测试NFC读卡命令
 */
static int cmd_nfc_test(int argc, char **argv)
{
    rt_uint8_t card_id[6];
    rt_uint8_t data[16];
    rt_uint8_t ret;

    (void)argc;
    (void)argv;

    rt_kprintf("\n========================================\n");
    rt_kprintf("NFC Card Test\n");
    rt_kprintf("========================================\n\n");

    /* 测试1: 读取卡号 */
    rt_kprintf("[Test 1] Reading card ID...\n");
    rt_kprintf("Please present your NFC card...\n");

    ret = nfc_read_id(card_id);
    if (ret == NFC_OK)
    {
        rt_kprintf("✓ Card ID: %02X%02X%02X%02X%02X%02X\n\n",
                  card_id[0], card_id[1], card_id[2],
                  card_id[3], card_id[4], card_id[5]);
    }
    else
    {
        rt_kprintf("✗ Failed to read card ID (code=%d)\n", ret);
        rt_kprintf("Possible reasons:\n");
        rt_kprintf("  1. Card not present\n");
        rt_kprintf("  2. Card too far (need <3cm)\n");
        rt_kprintf("  3. NFC module not initialized\n");
        rt_kprintf("  4. Wrong card type\n\n");
        return -1;
    }

    /* 测试2: 读取数据块 */
    rt_kprintf("[Test 2] Reading block 4...\n");
    rt_thread_mdelay(500);

    ret = nfc_read_block(4, data);
    if (ret == NFC_OK)
    {
        rt_kprintf("✓ Block 4 data: ");
        for (int i = 0; i < 16; i++)
        {
            rt_kprintf("%02X ", data[i]);
        }
        rt_kprintf("\n\n");
    }
    else
    {
        rt_kprintf("✗ Failed to read block 4 (code=%d)\n\n", ret);
        return -1;
    }

    /* 测试3: 写入数据块 */
    rt_kprintf("[Test 3] Writing test data to block 4...\n");
    rt_kprintf("Please present your NFC card again...\n");
    rt_thread_mdelay(1000);

    rt_memset(data, 0xAA, 16);  // 填充测试数据
    ret = nfc_write_block(4, data);
    if (ret == NFC_OK)
    {
        rt_kprintf("✓ Write successful!\n\n");

        /* 验证写入 */
        rt_kprintf("[Test 4] Verifying write...\n");
        rt_thread_mdelay(500);

        rt_memset(data, 0, 16);
        ret = nfc_read_block(4, data);
        if (ret == NFC_OK)
        {
            rt_kprintf("✓ Read back data: ");
            for (int i = 0; i < 16; i++)
            {
                rt_kprintf("%02X ", data[i]);
            }
            rt_kprintf("\n");

            /* 检查数据是否正确 */
            rt_bool_t ok = RT_TRUE;
            for (int i = 0; i < 16; i++)
            {
                if (data[i] != 0xAA)
                {
                    ok = RT_FALSE;
                    break;
                }
            }

            if (ok)
            {
                rt_kprintf("✓ Data verified!\n\n");
            }
            else
            {
                rt_kprintf("✗ Data mismatch!\n\n");
            }
        }
    }
    else
    {
        rt_kprintf("✗ Write failed (code=%d)\n", ret);
        rt_kprintf("Possible reasons:\n");
        rt_kprintf("  1. Card removed too quickly\n");
        rt_kprintf("  2. Block is write-protected\n");
        rt_kprintf("  3. Card type not supported\n\n");
        return -1;
    }

    rt_kprintf("========================================\n");
    rt_kprintf("NFC Test Completed!\n");
    rt_kprintf("========================================\n\n");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_nfc_test, nfc_test, Test NFC card read/write);

/**
 * @brief 快速读取NFC卡用户信息
 */
static int cmd_nfc_read(int argc, char **argv)
{
    rt_uint8_t card_id[6];
    rt_uint8_t data[NFC_BLOCK_SIZE];
    rt_uint8_t ret;

    (void)argc;
    (void)argv;

    rt_kprintf("\n========================================\n");
    rt_kprintf("NFC Card Quick Read\n");
    rt_kprintf("========================================\n\n");

    rt_kprintf("Please present your NFC card...\n\n");

    /* 读取卡号 */
    ret = nfc_read_id(card_id);
    if (ret != NFC_OK)
    {
        rt_kprintf("✗ Failed to read card (code=%d)\n", ret);
        rt_kprintf("Please check:\n");
        rt_kprintf("  - Card is present\n");
        rt_kprintf("  - Card is close enough (<3cm)\n\n");
        return -1;
    }

    rt_kprintf("✓ Card detected!\n\n");

    /* 读取指纹ID（块4） */
    ret = nfc_read_block(NFC_BLOCK_USER_ID, data);
    if (ret != NFC_OK)
    {
        rt_kprintf("✗ Failed to read user data\n\n");
        return -1;
    }

    rt_uint8_t fingerprint_id = data[0];

    /* 读取用户姓名（块5） */
    rt_thread_mdelay(100);
    ret = nfc_read_block(NFC_BLOCK_USER_NAME, data);
    if (ret != NFC_OK)
    {
        rt_kprintf("✗ Failed to read user name\n\n");
        return -1;
    }

    data[NFC_BLOCK_SIZE - 1] = '\0';  /* 确保字符串结束 */

    /* 显示用户信息 */
    rt_kprintf("========================================\n");
    rt_kprintf("Card Information\n");
    rt_kprintf("========================================\n");
    rt_kprintf("Card ID       : %02X%02X%02X%02X%02X%02X\n",
              card_id[0], card_id[1], card_id[2],
              card_id[3], card_id[4], card_id[5]);
    rt_kprintf("Fingerprint ID: %d\n", fingerprint_id);
    rt_kprintf("User Name     : %s\n", (char *)data);
    rt_kprintf("========================================\n\n");

    return 0;
}
MSH_CMD_EXPORT_ALIAS(cmd_nfc_read, nfc_read, Quick read NFC card info);

/**
 * @brief 人脸识别认证（第三种认证方式）
 */
auth_result_t simple_face_verify(const char *face_name, rt_uint8_t *result_id)
{
    /* 人脸名字到用户ID的映射表 */
    struct {
        const char *face_name;
        rt_uint8_t user_id;
        const char *user_name;
    } face_map[] = {
        {"cp",    1, "张三"},
        {"jj",    2, "李四"},
        {"eason", 3, "王五"}
    };

    rt_kprintf("\n========================================\n");
    rt_kprintf("Face Recognition Authentication\n");
    rt_kprintf("========================================\n");
    rt_kprintf("Detected Face: %s\n", face_name);

    /* 查找人脸对应的用户 */
    rt_uint8_t user_id = 0;
    const char *user_name = NULL;
    for (int i = 0; i < sizeof(face_map) / sizeof(face_map[0]); i++)
    {
        if (strcmp(face_name, face_map[i].face_name) == 0)
        {
            user_id = face_map[i].user_id;
            user_name = face_map[i].user_name;
            break;
        }
    }

    if (user_id == 0)
    {
        rt_kprintf("✗ Unknown face: %s\n", face_name);
        rt_kprintf("========================================\n\n");

        /* 发送验证失败消息到ESP32 */
        rt_device_t esp32_uart = rt_device_find("uart5");
        if (esp32_uart != RT_NULL)
        {
            const char *msg = "VERIFY_FAIL:FACE_UNKNOWN\n";
            rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
        }

        return AUTH_FAIL_FACE_UNKNOWN;
    }

    rt_kprintf("✓ Face matched!\n");
    rt_kprintf("========================================\n");
    rt_kprintf("Authentication Successful!\n");
    rt_kprintf("========================================\n");
    rt_kprintf("User ID       : %d\n", user_id);
    rt_kprintf("User Name     : %s\n", user_name);
    rt_kprintf("Auth Method   : Face Recognition\n");
    rt_kprintf("========================================\n\n");

    /* 读取MQ2气体浓度数据 */
    mq2_data_t mq2_data;
    rt_bool_t has_mq2 = (mq2_read_data(&mq2_data) == RT_EOK);
    if (has_mq2)
    {
        rt_kprintf("[MQ2] Gas=%dppm Level=%s\n\n",
                  mq2_data.gas_ppm, mq2_get_level_string(mq2_data.level));
    }

    /* 发送验证成功消息到ESP32 */
    rt_device_t esp32_uart = rt_device_find("uart5");
    if (esp32_uart != RT_NULL)
    {
        char msg[128];
        if (has_mq2)
        {
            rt_snprintf(msg, sizeof(msg), "VERIFY_OK:%d,FACE,%s,%d,%s\n",
                       user_id, user_name, mq2_data.gas_ppm,
                       mq2_get_level_string(mq2_data.level));
        }
        else
        {
            rt_snprintf(msg, sizeof(msg), "VERIFY_OK:%d,FACE,%s\n",
                       user_id, user_name);
        }
        rt_device_write(esp32_uart, 0, msg, rt_strlen(msg));
        rt_kprintf("[ESP32] Sent: %s", msg);
    }

    /* 返回结果 */
    if (result_id != RT_NULL)
    {
        *result_id = user_id;
    }

    return AUTH_OK;
}
