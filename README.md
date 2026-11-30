# ESP32-S3 绘本伴读开发板固件

这是 ESP32-S3 N16R8 开发板的固件，负责摄像头采集、连续翻页检测、图片上传、心跳和 BLE 配置。

## 当前网络结构

- 页面上传和心跳分别拥有独立的持久 TCP 连接，页面上传不会占用心跳连接。
- 请求使用 HTTP/1.1 `Connection: keep-alive`，正常响应后复用已有连接；只有连接断开或响应解析失败时才重连。
- 当前服务器地址为 `http://47.102.199.230:7860/`。
- 请求中的 `flattened` 当前为 `false`，因为当前版本上传的是摄像头原图，展平由服务端处理。
- 页面请求只携带服务端支持的字段，不发送 `clientEventId`。

## 配置

复制配置模板：

```powershell
Copy-Item src/device_config.local.example.h src/device_config.local.h
```

然后编辑 `src/device_config.local.h`，填写热点名称、热点密码和设备 ID。该文件已加入 `.gitignore`，不会提交到 GitHub。

## 编译、烧录和串口监视

在项目目录执行：

```powershell
$env:PLATFORMIO_CORE_DIR='D:\platformio'
python -m platformio run
python -m platformio run -t upload --upload-port COM7
python -m platformio device monitor --port COM7 --baud 115200
```

如果端口不是 COM7，请替换为设备管理器中显示的端口。

## 关键日志

- `WIFI_GOT_IP`：开发板已连上 Wi-Fi。
- `HEARTBEAT status=201`：心跳接口正常返回。
- `HTTP_UPLOAD_BEGIN` / `HTTP_RESULT`：页面上传开始和结果。
- `PAGE_UPLOAD_ATTEMPT`：页面上传尝试次数和结果。

## 目录结构

- `camera_service.*`：摄像头初始化与采集。
- `page_detection_service.*`：连续采样和翻页确认。
- `capture_service.*`：采集、JPEG 编码和上传调度。
- `persistent_https_connection.*`：可复用的 HTTP 持久连接和响应解析。
- `device_api_client.*`：页面、换书和预览接口。
- `heartbeat_service.*`：独立心跳任务。
- `ble_service.*`：设备 ID、Wi-Fi 和控制命令的 BLE 服务。
