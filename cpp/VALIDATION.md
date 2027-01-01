# Windows Qt M2 · 本地验证记录

2027-01-01，Windows x64 10.0.26300，Qt 6.10.3，MSVC 19.52.37029，Ninja Release。新目录从 vcpkg manifest 和固定 SHA-256 归档配置构建。SQLCipher 4.22.0，SQLite 3.55.0，OpenSSL 3.5.10。命令见 [构建说明](README.md)。

## 功能与隐私

最终源码分组执行 CTest，14/14 通过。无交互 7 项，交互回归 6 项，live_fixture 单独执行 1 项。测试卡需处于前台。两次额外压力测试因未获得焦点安全中止，窗口获得焦点后复测通过。测试只录制自有合成窗口。

| 用例 | 实测结果 |
|---|---|
| vault、encrypted_history、database_recovery | 密钥错误、缺失、截断、未知版本和损坏拒绝打开。不覆盖旧库。中途退出、WAL 恢复、v1 升级回滚、删除重启及中英文短词测试通过 |
| policy、redaction | 越界、非数、重叠及边缘遮罩检查。遮罩内变化不触发 OCR。OCR 异常、空白、敏感词、多个阶段取消无媒体写入 |
| protocol、session_limits | 请求顺序、错误类型、过期回复、20,000 次模拟短停留、跨午夜、时钟跳变、超时、资源上限 |
| native_interruptions | 向自有隐藏窗口发送 108 次会话及电源通知，12 次撤销。未自动重启，零历史。未实际锁屏或休眠 |
| windows、visibility | WGC 自有窗口、最小化和隐藏拒绝、双语 OCR 及加密往返通过 |
| control | 7 条演示记录、按应用过滤、搜索、OCR 词定位、缩放、收藏、遮罩、隐藏、异常重连和删除。QML 警告即失败 |
| thumbnails、slow_thumbnails | 600 个统计帧，正常解码 645，间隔 P95 17.15 ms。注入 18 ms 延迟后解码 644，间隔 P95 100.34 ms。末位置均为 96209。此项是 M0 虚拟列表压力测试，慢解码仍有卡顿 |
| live_fixture | 29.22 秒。真实桌面授权、拒绝旧确认、仅活动、黑色遮罩、WGC、双语 OCR、去重、敏感标题及原生密码框、切窗、撤销、在途暂停、断管、崩溃、丢心跳、重连保持暂停、查图、收藏、删除和缓存失效 |

独立包身份 TimeLens.RecorderCheck 验证通过，记录进程和测试卡均检测到包身份，完成后已注销。未安装证书。便携 ZIP 共 160 个文件，解压后仅保留系统 PATH，--self-test 和 5 个合成预览均返回 0。尚未在干净虚机验证安装。Windows OCR 桌面支持条件见 [Microsoft 文档](https://learn.microsoft.com/en-us/uwp/api/windows.media.ocr)。

## 十万条加密记录

使用 32 种 640×360 合成 PNG、遮罩缩略图和预先给定的中英文字段。每种查询运行 25 次，单列首次耗时，余下 24 次统计 P95。以下为取回最多 49 条的本机数据库调用耗时，不含输入防抖、界面刷新或十万次 OCR。

| 查询 | 旧索引 P95 毫秒 | 新索引 P95 毫秒 |
|---|---:|---:|
| 开发计划 | 280.82 | 1.99 |
| Go 时光机 | 257.94 | 1.59 |
| Go | 270.27 | 2.29 |
| notepad 关键词 | 274.83 | 3.81 |
| 稀有长词 | 0.27 | 3.04 |

[基线](bench/results/m2-scale-baseline.json) 和 [新版](bench/results/m2-scale-indexed.json) 使用相同生成器，数据库已用页从 458,956,800 增至 491,241,472 字节，约增加 7%。两次运行也改变了 SQLCipher 版本和后台负载，不能将差异全部归因于索引。新版通过 Unicode 分隔填充支持短词，由 FTS5 按 rowid 逆序取页，再关联正文。[FTS5 删除策略](https://www.sqlite.org/fts5.html#the_secure_delete_configuration_option) 与数据库 secure_delete 同时启用。

[另一次清理测试](bench/results/m2-scale-clear.json) 在同等规模下单条删除 78 ms，最近 15 分钟 225 条 1.64 秒，清除剩余记录 13.4 秒。验证已有读连接、重开后查询无结果并能写入新编号。这些数据采自新增应用精确筛选和收藏辅助索引之前，最终精确筛选经过功能测试。

## 尚未消除的资源增长

[初测](bench/results/m2-soak-175.json) 和 [复测](bench/results/m2-soak-125.json) 各 6 次启停、30 张实际 WGC 截图。逐张核对两种图片的黑色区域、OCR 不含隐藏数字、暂停后无新增及最终清空。初测 175% 缩放句柄 424 → 542，复用 D3D11 设备后 125% 缩放句柄 527 → 587，后一次峰值工作集约 81.1 MiB。环境不同，不宜据此估算长期资源消耗。

同机 --resources 分项探针连续 14 轮，原实现截图阶段 620 → 672，复用设备后 688 → 716，后续单独 OCR 14 次均为 765。每个目标仍独立创建会话和帧池。每次截图前检查句柄，无法读取或达到 2048 即中止并断开，需重新连接和授权。该保护只限制风险，增长根因仍需排查。未完成多屏、真实休眠锁屏、全量语言与应用兼容性、低磁盘和 72 小时长测。

## 合成界面

[首次使用](docs/welcome.png) · [隐私中心](docs/privacy.png) · [遮罩](docs/mask.png) · [时间轴](docs/timeline.png) · [识别文字](docs/ocr.png)
