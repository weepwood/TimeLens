# TimeLens · Windows M0 实测与 M1 初版

## 已复核

|检查|结果|边界|
|---|---|---|
|普通运行与包身份|同一测试窗口的 WGC 帧经系统 OCR 后直传 Go。PNG 10,286 字节，关闭加密库后重开，TIMELENS、时光、光机及中英文联合查询均命中，原始 OCR 与图片逐字节一致，删除后媒体与索引均为空|合成窗口，未扩大到真实私人应用。包测试通过应用本地临时文件传输合成内容|
|MSIX|MakeAppx、临时自签名、解包、开发模式注册、激活、注销均成功|没有修改信任库，未做受信任安装、升级或商店发布|
|加密存储|Windows 凭据往返，SQLCipher 错误密钥拒绝，WAL 子进程非正常退出后已提交记录恢复、未提交删除回滚，主库与 WAL/SHM 均未找到合成明文标记|检测固定标记不能证明不存在所有泄露。未做整机断电、物理擦除或系统缓存审计|
|浏览器|Chrome for Testing 和 Edge 隔离配置实际加载扩展，均完成 5/5 次宿主调用，含前台空白标签真实切换。测试宿主临时注册已清理|断连、普通模式标志、导航代数为模拟信号。未开通 URL、网页截图或隐私窗口访问|
|M1 应用活动|独立样例进程获得前台后，6 次采样合并成一个时段，跨度 1547 ms。授权校验、跨日、暂停分段、重开、截断、删除与过期清理通过|前台专项使用约 300 ms 采样，绕开用户空闲计时。日常设置为 2 秒，锁屏、睡眠及多屏切换仍需更广泛测试|
|M1 桌面|Windows Wails + WebView2 实际加载本地界面，独立临时库跑通保存允许列表、开始、两次模拟应用采样、暂停、渲染、名称过滤及忘记最近五分钟|未在日常资料库中开启真实后台记录，托盘交互和长时功耗尚未完整验收|

## 上游实验

脚本 scripts/compare.py 在独立 Python 依赖目录运行，未启动任何全桌面采集。

- [ActivityWatch aw-core](https://github.com/ActivityWatch/aw-core/tree/da82acca1cc83ee0555ca9f2bf95c9f7b216383e) 的 heartbeat_reduce 在五个样本 A0、A2、B4、B6、B20 和 5 秒合并窗口下产生 A 2 秒、B 2 秒、B 0 秒三个时段。Go 端保留同样的间隔规则并在暂停时显式切断。
- [Windrecorder](https://github.com/yuka-friends/Windrecorder/tree/df06bfb4af4fc122b72e05a6b9e56a138b62bb0f) 的 FrameChangeDetector 对本机探针 PNG 首次、重复、改为空白的相似度分别为 0、1、0。该模块仅用于对照，不分发 Python 和 OpenCV。M2 再测局部变化和性能。
- 桌面使用 Wails v2、energye/systray、go-keyring、go-sqlcipher，锁定版本在 go.mod。当前绑定内置较旧 SQLCipher，仅供开发试用。正式发布前需要更新与审计依赖，验证迁移和故障恢复。Mac 真机按计划暂缓。

详细操作见 [Windows 使用与测试](Windows.md)。旧版 M0 报告作为第一轮历史记录保存。
