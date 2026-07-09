/*
 * ESP32 + 4x4 Matrix Keypad Test
 * 测试4x4矩阵键盘扫描功能
 *
 * 硬件连接:
 * 键盘引脚    ESP32引脚
 * -----------------------
 * ROW1   →   GPIO13
 * ROW2   →   GPIO12
 * ROW3   →   GPIO14
 * ROW4   →   GPIO15
 * COL1   →   GPIO16
 * COL2   →   GPIO4
 * COL3   →   GPIO5
 * COL4   →   GPIO6
 *
 * 注意：GPIO17和GPIO18已被STM32串口占用，不能使用
 *
 * 键盘布局:
 * 1  2  3  A
 * 4  5  6  B
 * 7  8  9  C
 * *  0  #  D
 */

// 行引脚定义（输出）
const int rowPins[4] = {13, 12, 14, 15};

// 列引脚定义（输入，带上拉）
const int colPins[4] = {16, 4, 5, 6};

// 按键映射表
const char keyMap[4][4] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// 上一次按键状态（用于消抖）
char lastKey = '\0';
unsigned long lastKeyTime = 0;
const unsigned long debounceDelay = 50; // 消抖延时50ms

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== ESP32 4x4 Keypad Test ===");
  Serial.println("Press any key on the keypad...\n");

  // 初始化键盘引脚
  initKeypad();
}

void loop() {
  // 扫描键盘
  char key = scanKeypad();

  // 如果检测到按键
  if (key != '\0') {
    // 消抖处理
    if (key != lastKey || (millis() - lastKeyTime) > debounceDelay) {
      Serial.print("Key Pressed: ");
      Serial.println(key);

      // 根据按键显示功能说明
      printKeyFunction(key);

      lastKey = key;
      lastKeyTime = millis();
    }
  } else {
    // 没有按键时，重置状态
    if (lastKey != '\0' && (millis() - lastKeyTime) > debounceDelay) {
      lastKey = '\0';
    }
  }

  delay(10); // 短暂延时，避免CPU占用过高
}

// 初始化键盘引脚
void initKeypad() {
  // 设置行引脚为输出，初始为高电平
  for (int i = 0; i < 4; i++) {
    pinMode(rowPins[i], OUTPUT);
    digitalWrite(rowPins[i], HIGH);
  }

  // 设置列引脚为输入，启用内部上拉
  for (int i = 0; i < 4; i++) {
    pinMode(colPins[i], INPUT_PULLUP);
  }

  Serial.println("Keypad initialized!");
}

// 扫描键盘
char scanKeypad() {
  // 遍历每一行
  for (int row = 0; row < 4; row++) {
    // 拉低当前行
    digitalWrite(rowPins[row], LOW);

    // 检测每一列
    for (int col = 0; col < 4; col++) {
      // 如果列引脚被拉低，说明该位置的按键被按下
      if (digitalRead(colPins[col]) == LOW) {
        // 恢复当前行
        digitalWrite(rowPins[row], HIGH);

        // 返回按键字符
        return keyMap[row][col];
      }
    }

    // 恢复当前行
    digitalWrite(rowPins[row], HIGH);
  }

  // 没有按键被按下
  return '\0';
}

// 打印按键功能说明
void printKeyFunction(char key) {
  Serial.print("  Function: ");

  switch (key) {
    case '1':
      Serial.println("Jump to Main Page");
      break;
    case '2':
      Serial.println("Jump to Temperature Page");
      break;
    case '3':
      Serial.println("Jump to Humidity Page");
      break;
    case '4':
      Serial.println("Jump to Gas Page");
      break;
    case '5':
      Serial.println("Jump to System Page");
      break;
    case '6':
      Serial.println("Jump to History Page");
      break;
    case '7':
      Serial.println("Jump to Settings Page");
      break;
    case '8':
      Serial.println("Jump to About Page");
      break;
    case '9':
      Serial.println("Jump to Help Page");
      break;
    case 'A':
      Serial.println("Previous Page");
      break;
    case 'B':
      Serial.println("Next Page");
      break;
    case 'C':
      Serial.println("Confirm");
      break;
    case 'D':
      Serial.println("Exit");
      break;
    case '*':
      Serial.println("Return to Main");
      break;
    case '0':
      Serial.println("Refresh Data");
      break;
    case '#':
      Serial.println("Open Menu");
      break;
    default:
      Serial.println("Unknown");
      break;
  }

  Serial.println();
}
