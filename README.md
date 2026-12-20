# CampSwap 校园二手交易平台

基于 Qt 6 Quick + SQLite 的校园二手交易桌面程序，支持单机模式和局域网客户端/服务端模式。

## 功能

- 学号注册、登录、管理员审核、账号封禁、密码加盐哈希存储
- 商品发布/编辑/下架/审核、图片上传与展示
- 预定订单、完成/取消订单、个人中心
- 密码找回申请、管理员审核、凭证重置
- 局域网模式：服务端统一保存数据库与图片，多台客户端共享数据

## 构建要求

- Qt 6.5 及以上，需安装 `Quick`、`QuickControls2`、`QuickDialogs2`、`Sql`、`Gui`、`Network`、`HttpServer` 模块
- CMake 3.21+、C++17 编译器

```bash
cmake -S . -B build/Desktop_Qt_6_11_1-Debug -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PREFIX_PATH=/opt/Qt/6.11.1/gcc_64
cmake --build build/Desktop_Qt_6_11_1-Debug -j4
```

> 注意：系统自带 Qt 若缺少 `Qt6HttpServer` 模块，需要切换到安装有 Qt HttpServer 的套件，否则会报 `Qt6::HttpServer` 找不到。

## 运行模式

程序入口为 `build/Desktop_Qt_6_11_1-Debug/appCampSwap`（Windows 下为 `appCampSwap.exe`）。

### 单机模式

直接运行，使用本机数据库：

```bash
./appCampSwap
```

### 局域网模式

1. 在一台电脑启动服务端（终端保持运行，不显示主界面），并放行防火墙 TCP 端口：

```bash
./appCampSwap --server --port 8080
```

终端会打印可用的局域网地址，例如 `http://192.168.1.20:8080`。

2. 在其他电脑启动客户端连接服务端：

```bash
./appCampSwap --connect 192.168.1.20:8080
```

也可以只运行客户端，在登录页点击 **连接设置**，输入 `服务端IP:端口`，测试连接后选择 **连接服务器**；同一入口也可切回单机模式，无需重启程序。

3. 验证服务是否可达：

```bash
curl http://192.168.1.20:8080/api/ping
```

返回包含 `CampSwap` 的 JSON 即表示服务端正常。

### 参数说明

| 参数 | 说明 |
| --- | --- |
| `--server` / `-s` | 以服务端模式启动 |
| `--port <端口>` / `--port=<端口>` | 服务端监听端口，默认 `8080` |
| `--connect <地址>` / `--connect=<地址>` | 以客户端模式连接服务端，未写协议默认 `http://`，未写端口默认 `8080` |
| `--help` / `-h` | 显示命令行帮助 |

## 默认账号

服务端或单机模式首次初始化数据库时会创建管理员账号：

- 账号：`admin`
- 密码：`admin123`

管理员登录后可在“管理后台”审核商品、处理密码找回和封禁账号。用于密码找回审核前，请先修改默认管理员密码。

## 常见问题

- **客户端提示连接失败/超时**：确认服务端已执行 `--server`、两端在同一局域网、客户端填写的是服务端局域网 IP 而不是 `127.0.0.1`、防火墙已放行端口。
- **测试连接提示不是有效服务端**：检查端口是否填错，或该端口是否被其他程序占用；可用 `curl http://IP:端口/api/ping` 确认。
- **开启了代理/Clash 后连不上局域网**：将局域网地址加入代理绕过列表或关闭 TUN/全局代理后重试。
- **在 Qt Creator 中直接运行仍是单机模式**：需要在运行配置的 `Command line arguments` 中填写 `--connect <IP>:端口`，或在界面内通过“连接设置”切换。
