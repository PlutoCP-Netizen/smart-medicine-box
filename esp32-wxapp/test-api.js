// API测试脚本
const http = require('http');

const BASE_URL = 'http://localhost:3000';

// 颜色输出
const colors = {
  reset: '\x1b[0m',
  green: '\x1b[32m',
  red: '\x1b[31m',
  yellow: '\x1b[33m',
  blue: '\x1b[34m'
};

function log(color, message) {
  console.log(`${colors[color]}${message}${colors.reset}`);
}

// HTTP请求函数
function request(method, path, data = null) {
  return new Promise((resolve, reject) => {
    const url = new URL(path, BASE_URL);
    const options = {
      method: method,
      headers: {
        'Content-Type': 'application/json'
      }
    };

    const req = http.request(url, options, (res) => {
      let body = '';
      res.on('data', chunk => body += chunk);
      res.on('end', () => {
        try {
          resolve({
            status: res.statusCode,
            data: JSON.parse(body)
          });
        } catch (e) {
          resolve({
            status: res.statusCode,
            data: body
          });
        }
      });
    });

    req.on('error', reject);

    if (data) {
      req.write(JSON.stringify(data));
    }

    req.end();
  });
}

// 测试函数
async function runTests() {
  console.log('========================================');
  log('blue', '  ESP32环境监测系统 - API测试');
  console.log('========================================\n');

  let passed = 0;
  let failed = 0;

  // 测试1: 健康检查
  try {
    log('yellow', '[1/5] 测试健康检查...');
    const res = await request('GET', '/api/health');
    if (res.status === 200 && res.data.status === 'ok') {
      log('green', '✓ 健康检查通过');
      console.log(`  服务器运行时间: ${res.data.uptime.toFixed(2)}秒`);
      console.log(`  历史数据条数: ${res.data.dataCount}`);
      passed++;
    } else {
      log('red', '✗ 健康检查失败');
      failed++;
    }
  } catch (err) {
    log('red', '✗ 服务器未启动！');
    log('red', '  请先运行: npm start');
    process.exit(1);
  }
  console.log('');

  // 测试2: 上传数据
  try {
    log('yellow', '[2/5] 测试上传数据...');
    const testData = {
      temperature: 25.5,
      humidity: 60,
      gas: 300
    };
    const res = await request('POST', '/api/sensor/upload', testData);
    if (res.status === 200 && res.data.success) {
      log('green', '✓ 数据上传成功');
      console.log(`  温度: ${res.data.data.temperature}°C`);
      console.log(`  湿度: ${res.data.data.humidity}%`);
      console.log(`  气体: ${res.data.data.gas}ppm`);
      passed++;
    } else {
      log('red', '✗ 数据上传失败');
      failed++;
    }
  } catch (err) {
    log('red', '✗ 上传数据出错: ' + err.message);
    failed++;
  }
  console.log('');

  // 等待一下，让数据保存
  await new Promise(resolve => setTimeout(resolve, 100));

  // 测试3: 获取最新数据
  try {
    log('yellow', '[3/5] 测试获取最新数据...');
    const res = await request('GET', '/api/sensor/latest');
    if (res.status === 200 && res.data.temperature !== undefined) {
      log('green', '✓ 获取最新数据成功');
      console.log(`  温度: ${res.data.temperature}°C`);
      console.log(`  湿度: ${res.data.humidity}%`);
      console.log(`  气体: ${res.data.gas}ppm`);
      passed++;
    } else {
      log('red', '✗ 获取最新数据失败');
      failed++;
    }
  } catch (err) {
    log('red', '✗ 获取数据出错: ' + err.message);
    failed++;
  }
  console.log('');

  // 测试4: 获取历史数据
  try {
    log('yellow', '[4/5] 测试获取历史数据...');
    const res = await request('GET', '/api/sensor/history?type=temperature&limit=5');
    if (res.status === 200 && Array.isArray(res.data)) {
      log('green', '✓ 获取历史数据成功');
      console.log(`  数据条数: ${res.data.length}`);
      if (res.data.length > 0) {
        console.log(`  最新记录: ${res.data[res.data.length - 1].time} - ${res.data[res.data.length - 1].value}`);
      }
      passed++;
    } else {
      log('red', '✗ 获取历史数据失败');
      failed++;
    }
  } catch (err) {
    log('red', '✗ 获取历史数据出错: ' + err.message);
    failed++;
  }
  console.log('');

  // 测试5: 获取统计信息
  try {
    log('yellow', '[5/5] 测试获取统计信息...');
    const res = await request('GET', '/api/sensor/stats?type=temperature');
    if (res.status === 200 && res.data.max !== undefined) {
      log('green', '✓ 获取统计信息成功');
      console.log(`  最大值: ${res.data.max}°C`);
      console.log(`  平均值: ${res.data.avg}°C`);
      console.log(`  最小值: ${res.data.min}°C`);
      console.log(`  数据量: ${res.data.count}条`);
      passed++;
    } else {
      log('red', '✗ 获取统计信息失败');
      failed++;
    }
  } catch (err) {
    log('red', '✗ 获取统计信息出错: ' + err.message);
    failed++;
  }
  console.log('');

  // 测试结果
  console.log('========================================');
  log('blue', '  测试结果');
  console.log('========================================');
  log('green', `✓ 通过: ${passed}/5`);
  if (failed > 0) {
    log('red', `✗ 失败: ${failed}/5`);
  }
  console.log('========================================\n');

  if (passed === 5) {
    log('green', '🎉 所有测试通过！API工作正常');
    log('green', '现在可以在小程序中使用了');
  } else {
    log('yellow', '⚠️  部分测试失败，请检查服务器日志');
  }
  console.log('');
}

// 运行测试
runTests().catch(err => {
  log('red', '测试出错: ' + err.message);
  process.exit(1);
});
