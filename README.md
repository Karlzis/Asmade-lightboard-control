# ASMADE 卓兴灯光控制台

Windows 桌面工具，使用 C++17、Qt Widgets 和 Qt Serial Port。
支持离线模拟及 RS-232 连接，面向 5V、24V 两种八路灯光控制板。
模拟验收已通过。24V 实板已验证九个寄存器读取和 CH5 单路调光，
5V 实板、开关写入和断电保存待联调。

[设计文档](docs/design.md) · [交互原型](demo/index.html)（下载后用浏览器打开）

## 使用

解压 Windows 包后，双击 `AsmadeLightboard.exe`，保留同目录运行库和
`platforms` 等子目录。程序默认连接 **24V 模拟板 COM3**。

1. 选择型号和串口。切换模拟设备或断开重连会重新载入该设备上次保存的参数。
2. 拖动滑块并松开，或输入亮度后回车。批量调光需点击“应用到全部通道”。
3. 点击右上角“模拟模式”可让下一次 CH3 写入模拟超时或 CRC 错误。
   写入可能已经生效，看到“未确认”时请点击“读取全部”重新同步。
4. 所有寄存器均已确认后，可点击“保存参数”。模拟模式按型号和端口
   保存在当前用户的 Qt 设置中，实板模式会再次询问是否写入板载存储器。

### 实板联调

从右上角切换到“实板串口”，选择型号及实际 COM 口，点击“连接设备”。
连接后先读地址 `01` 至 `09`。切换设备前先断开。

串口固定为 115200 bps、8 位数据、无校验、无流控。24V 实板测试使用
**1 个停止位、CRC 低字节在前**。若其他板卡要求高字节在前，可在连接时选择。
高电平有效、保存数据 0x00、超时 500 ms 是暂定值。
首次联调请先核对读数、CRC 字节序和开关位，
再逐路验证调光、开关及保存。保存回复仅表示板卡应答，持久化需断电重启验证。

## Windows 构建和测试

已验证 Qt 5.14.1 MinGW 64 位、MinGW 7.3、CMake 3.31.6。
需要 Qt Widgets、Serial Port、Test 组件及 CMake 3.21 以上版本。
以下命令在项目根目录用 PowerShell 运行，CMake 和 CTest 应在 PATH 中。
旧版 MinGW 对中文路径支持有限，建议工具和源码均使用英文路径。
如源码目录含中文，可用 `subst.exe L: "$PWD"` 临时映射到空闲盘符，
在 L 盘根目录运行命令，结束后返回原目录并执行 `subst.exe L: /D`。

```powershell
$qt = 'C:\Qt\Qt5.14.1'
$kit = "$qt\5.14.1\mingw73_64"
$env:Path = "$qt\Tools\mingw730_64\bin;$kit\bin;$env:Path"
cmake -S . -B build/desktop -G "MinGW Makefiles" `
    -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$kit"
cmake --build build/desktop --parallel 4
ctest --test-dir build/desktop --output-on-failure
.\tools\package-windows.ps1
```

测试覆盖报文、异步会话、模拟设备和 Qt 界面，不向真实设备发送数据。
打包脚本输出 `out/AsmadeLightboard-win64` 和同名 ZIP。
再次打包时用 `-OutputDir out/AsmadeLightboard-v2` 指定尚不存在的目录。

## 首版功能（MVP）

- 选择串口并连接控制板，读取 8 路当前亮度。
- 通过滑块或数字输入框调节单路亮度（0～255），写入后回读确认。
- 统一设置 8 路亮度，按板卡型号控制开关，按需保存参数。
- 5V 板支持 CH5～CH8 开关，24V 板支持全部 8 路开关。
- 通信超时或 CRC 校验失败时，提示出错的通道和原因。
- 通过通信日志查看系统事件和收发记录。
- 没有实板时，可用离线模拟模式体验调光流程。

## 验收示例

分别连接 5V 和 24V 控制板，将第 3 路亮度从 64 调至 128。
重新读取全部通道，第 3 路应显示 128，其余 7 路应保持原值。

传感器读数和状态诊断留待后续版本讨论。
