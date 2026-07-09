#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32-STM32 通信自动化测试脚本
用于测试ESP32与STM32之间的串口通信功能

使用方法：
    python test_esp32_stm32_comm.py COM3

依赖：
    pip install pyserial
"""

import serial
import time
import sys
import argparse

class ESP32STM32Tester:
    """ESP32-STM32通信测试类"""

    def __init__(self, port, baudrate=115200, timeout=2):
        """
        初始化测试器

        Args:
            port: 串口号（如 COM3 或 /dev/ttyUSB0）
            baudrate: 波特率（默认115200）
            timeout: 超时时间（秒）
        """
        self.port = port
        self.baudrate = baudrate
        self.timeout = timeout
        self.ser = None
        self.test_results = []

    def connect(self):
        """连接串口"""
        try:
            self.ser = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                timeout=self.timeout
            )
            print(f"✅ 已连接到 {self.port} (波特率: {self.baudrate})")
            time.sleep(0.5)  # 等待串口稳定
            return True
        except Exception as e:
            print(f"❌ 连接失败: {e}")
            return False

    def disconnect(self):
        """断开串口"""
        if self.ser and self.ser.is_open:
            self.ser.close()
            print(f"✅ 已断开 {self.port}")

    def send_command(self, cmd):
        """
        发送命令到STM32

        Args:
            cmd: 命令字符串（不含换行符）

        Returns:
            响应字符串，失败返回None
        """
        try:
            # 清空接收缓冲区
            self.ser.reset_input_buffer()

            # 发送命令
            cmd_with_newline = cmd + '\n'
            self.ser.write(cmd_with_newline.encode('utf-8'))
            print(f"📤 发送: {cmd}")

            # 等待响应
            time.sleep(0.1)

            # 读取响应
            if self.ser.in_waiting > 0:
                response = self.ser.readline().decode('utf-8').strip()
                print(f"📥 收到: {response}")
                return response
            else:
                print(f"⚠️  无响应")
                return None

        except Exception as e:
            print(f"❌ 发送失败: {e}")
            return None

    def test_ping(self):
        """测试心跳命令"""
        print("\n" + "="*50)
        print("测试1: PING 心跳测试")
        print("="*50)

        response = self.send_command("PING")

        if response == "PONG":
            print("✅ 测试通过: 心跳正常")
            self.test_results.append(("PING", True))
            return True
        else:
            print(f"❌ 测试失败: 期望 'PONG', 收到 '{response}'")
            self.test_results.append(("PING", False))
            return False

    def test_get_temp(self):
        """测试温湿度读取"""
        print("\n" + "="*50)
        print("测试2: GET_TEMP 温湿度读取")
        print("="*50)

        response = self.send_command("GET_TEMP")

        if response and response.startswith("TEMP:"):
            try:
                data = response.split(":")[1]
                temp, humi = data.split(",")
                temp = int(temp)
                humi = int(humi)
                print(f"✅ 测试通过: 温度={temp}°C, 湿度={humi}%")
                self.test_results.append(("GET_TEMP", True))
                return True
            except:
                print(f"❌ 测试失败: 数据格式错误 '{response}'")
                self.test_results.append(("GET_TEMP", False))
                return False
        elif response == "TEMP:ERROR":
            print("⚠️  DHT11读取失败（传感器可能未连接）")
            self.test_results.append(("GET_TEMP", False))
            return False
        else:
            print(f"❌ 测试失败: 无效响应 '{response}'")
            self.test_results.append(("GET_TEMP", False))
            return False

    def test_get_hr(self):
        """测试心率血氧读取"""
        print("\n" + "="*50)
        print("测试3: GET_HR 心率血氧读取")
        print("="*50)
        print("⚠️  请将手指放在MAX30102传感器上...")
        time.sleep(2)

        response = self.send_command("GET_HR")

        if response and response.startswith("HR:"):
            try:
                data = response.split(":")[1]
                hr, spo2 = data.split(",")
                hr = int(hr)
                spo2 = int(spo2)
                print(f"✅ 测试通过: 心率={hr}bpm, 血氧={spo2}%")
                self.test_results.append(("GET_HR", True))
                return True
            except:
                print(f"❌ 测试失败: 数据格式错误 '{response}'")
                self.test_results.append(("GET_HR", False))
                return False
        elif response == "HR:ERROR":
            print("⚠️  MAX30102读取失败（手指可能未放置或传感器未连接）")
            self.test_results.append(("GET_HR", False))
            return False
        else:
            print(f"❌ 测试失败: 无效响应 '{response}'")
            self.test_results.append(("GET_HR", False))
            return False

    def test_servo_control(self):
        """测试舵机控制"""
        print("\n" + "="*50)
        print("测试4: SERVO 舵机控制")
        print("="*50)

        # 测试打开舵机
        print("📍 测试打开舵机...")
        response = self.send_command("SERVO_OPEN:1")

        if response == "SERVO:OK":
            print("✅ 打开舵机成功")
            time.sleep(1)

            # 测试关闭舵机
            print("📍 测试关闭舵机...")
            response = self.send_command("SERVO_CLOSE:1")

            if response == "SERVO:OK":
                print("✅ 测试通过: 舵机控制正常")
                self.test_results.append(("SERVO", True))
                return True
            else:
                print(f"❌ 关闭舵机失败: '{response}'")
                self.test_results.append(("SERVO", False))
                return False
        else:
            print(f"❌ 测试失败: 打开舵机失败 '{response}'")
            self.test_results.append(("SERVO", False))
            return False

    def test_led_control(self):
        """测试LED控制"""
        print("\n" + "="*50)
        print("测试5: LED 控制")
        print("="*50)

        colors = [
            ("红色", "1,0,0"),
            ("绿色", "0,1,0"),
            ("蓝色", "0,0,1"),
            ("关闭", "0,0,0")
        ]

        all_ok = True
        for color_name, rgb in colors:
            print(f"📍 测试LED {color_name}...")
            response = self.send_command(f"LED_SET:{rgb}")

            if response == "LED:OK":
                print(f"✅ LED {color_name} 成功")
                time.sleep(0.5)
            else:
                print(f"❌ LED {color_name} 失败: '{response}'")
                all_ok = False

        if all_ok:
            print("✅ 测试通过: LED控制正常")
            self.test_results.append(("LED", True))
        else:
            print("❌ 测试失败: LED控制异常")
            self.test_results.append(("LED", False))

        return all_ok

    def test_motor_control(self):
        """测试电机控制"""
        print("\n" + "="*50)
        print("测试6: MOTOR 电机控制")
        print("="*50)
        print("⚠️  注意：电机将会转动！")
        time.sleep(1)

        # 测试正转
        print("📍 测试电机正转...")
        response = self.send_command("MOTOR_CTRL:1,800")

        if response == "MOTOR:OK":
            print("✅ 电机正转成功")
            time.sleep(2)

            # 测试停止
            print("📍 测试电机停止...")
            response = self.send_command("MOTOR_CTRL:0,0")

            if response == "MOTOR:OK":
                print("✅ 测试通过: 电机控制正常")
                self.test_results.append(("MOTOR", True))
                return True
            else:
                print(f"❌ 电机停止失败: '{response}'")
                self.test_results.append(("MOTOR", False))
                return False
        else:
            print(f"❌ 测试失败: 电机正转失败 '{response}'")
            self.test_results.append(("MOTOR", False))
            return False

    def test_unknown_command(self):
        """测试未知命令处理"""
        print("\n" + "="*50)
        print("测试7: 未知命令处理")
        print("="*50)

        response = self.send_command("INVALID_CMD")

        if response and response.startswith("ERROR:"):
            print("✅ 测试通过: 正确处理未知命令")
            self.test_results.append(("ERROR_HANDLING", True))
            return True
        else:
            print(f"❌ 测试失败: 未正确处理未知命令 '{response}'")
            self.test_results.append(("ERROR_HANDLING", False))
            return False

    def run_all_tests(self):
        """运行所有测试"""
        print("\n" + "🚀"*25)
        print("ESP32-STM32 通信自动化测试")
        print("🚀"*25)

        if not self.connect():
            return False

        try:
            # 运行所有测试
            self.test_ping()
            time.sleep(0.5)

            self.test_get_temp()
            time.sleep(0.5)

            self.test_get_hr()
            time.sleep(0.5)

            self.test_servo_control()
            time.sleep(0.5)

            self.test_led_control()
            time.sleep(0.5)

            self.test_motor_control()
            time.sleep(0.5)

            self.test_unknown_command()

            # 打印测试结果
            self.print_summary()

        finally:
            self.disconnect()

    def print_summary(self):
        """打印测试总结"""
        print("\n" + "="*50)
        print("测试总结")
        print("="*50)

        passed = sum(1 for _, result in self.test_results if result)
        total = len(self.test_results)

        for test_name, result in self.test_results:
            status = "✅ 通过" if result else "❌ 失败"
            print(f"{test_name:20s} : {status}")

        print("="*50)
        print(f"总计: {passed}/{total} 通过")

        if passed == total:
            print("🎉 所有测试通过！")
        else:
            print("⚠️  部分测试失败，请检查硬件连接和配置")


def main():
    """主函数"""
    parser = argparse.ArgumentParser(
        description='ESP32-STM32 通信自动化测试脚本'
    )
    parser.add_argument(
        'port',
        help='串口号（如 COM3 或 /dev/ttyUSB0）'
    )
    parser.add_argument(
        '-b', '--baudrate',
        type=int,
        default=115200,
        help='波特率（默认115200）'
    )
    parser.add_argument(
        '-t', '--timeout',
        type=float,
        default=2.0,
        help='超时时间（秒，默认2.0）'
    )

    args = parser.parse_args()

    # 创建测试器并运行测试
    tester = ESP32STM32Tester(
        port=args.port,
        baudrate=args.baudrate,
        timeout=args.timeout
    )

    tester.run_all_tests()


if __name__ == '__main__':
    main()
