<!-- translated from docs/home-assistant.md, sha256 c6782d365af5 -->
# Home Assistant 与 Boréale 代理

Pulka 可以告诉 [Home Assistant](https://www.home-assistant.io/) 它在做什么：剩余的下载、正在进行的下载、SD 卡的剩余空间。它通过 **Boréale 代理**来实现，这是一个在主机后台运行的小程序，为所有 Boréale 自制软件（目前是 PlayGuard 和 Pulka）保持与你的 MQTT broker 的同一个连接。每个自制软件把自己的信息和指令加进去；代理则自行发布主机本身的信息。

你需要一个 MQTT broker（Home Assistant 的 Mosquitto 加载项就可以）、Home Assistant 中的 [Boréale 集成](https://github.com/boreale-labs/boreale-ha)，以及主机上的 Atmosphère（代理是一个 sysmodule）。

## 在 Home Assistant 中会出现什么

- **仅由代理提供**，没有打开任何自制软件时：主机的硬件、电源、网络和存储、它是否在线以及上次出现的时间，以及 Boréale 自制软件的通知。
- **有 Pulka 时**：*Pulka 剩余下载*、*Pulka 下载进度*、*Pulka 最近安装*、*Pulka SD 卡剩余空间*、*Pulka 正在下载*和 *Pulka 下载问题*，以及按钮*暂停 Pulka 下载*和*继续 Pulka 下载*。它们在 Pulka 打开时出现，在它关闭时变为不可用。这两个按钮可以暂停和继续队列。正在下载的游戏和上次失败的原因也会一并发送，由集成显示。中断后由 Pulka 自动重试的下载在放弃之前算作剩余，而不算失败。
- **有 PlayGuard 时**：家长控制、游戏时间、游戏，以及来自 Home Assistant 的指令，详见它自己的文档。

## 从 Pulka 中设置

1. **连接 › Home Assistant › 与代理服务器（Broker）的连接**：开启*连接到 broker*，并填写 broker 的地址和端口；如果它使用安全连接，则开启*安全连接 (TLS)*；再填写它要求的用户名和密码。这些设置是共享的：PlayGuard 和代理读取同一个文件（`sd:/config/boreale/link.conf`），所以只需设置一次。
2. **连接 › 组件**，再次选择 **Boréale 代理**：选择**安装**。Pulka 自带一份代理的副本，把它放到 SD 卡上，启动它并检查它是否应答；如果新的没有应答，就会放回之前的那个。**随主机启动**会让它在重启后继续运行。
3. 在 Home Assistant 中添加 Boréale 集成：它会自己在 broker 上找到这台主机。

之后，同一个页面还会提供：有更新的代理发布时的**更新**、**立即停止**或**立即启动**、**回到上一个版本**，以及**移除**。停止或更新会让代理干净地离开 broker，所以 Home Assistant 会看到主机下线，而不是等待超时。

## 代理的版本

代理有自己的版本号，与 Pulka 的版本号无关。上一个画面里的**立即检查**和**每天检查**会到 GitHub 查询它的发布版本；没有你的同意，不会安装任何东西。Pulka 只提供它能与之通信的代理。**版本与兼容性**列出最近的版本，并说明什么时候要先更新 Pulka。

Pulka 开发版自带的代理可能来自某个提交，而不是发布版本：这时它显示为 `main` 加上该提交。它不会自行更新；有更新的发布版本时，用**回到正式版本**来安装。

## 发布 Pulka 的状态

*连接 › Home Assistant › 发布 Pulka 的状态（Boréale 代理）*决定 Pulka 是否与代理通信。关闭时，它保持沉默：没有下载、没有剩余空间、没有按钮，它的实体会变为不可用。代理和其他自制软件不受影响。

## 须知

- 代理和 Pulka 发布的内容只会发到*你的* broker。
- 代理服务器的密码保存在 SD 卡的 `link.conf` 中。当卡上登记的所有自制软件和代理都能打开时，Pulka 会为本主机加密它（Switch 2 上暂不加密）；在此之前仍为明文。其他作者自行读取该文件的自制软件将无法再获得加密后的密码。请使用只能访问本主机主题的用户，并在代理服务器支持时使用 TLS。
- 不使用 TLS 的 MQTT 代理服务器同样需要你同意：密码以明文发送，读到它的人可以发送指令。如果代理服务器在互联网上，每条指令都需在主机上确认。为此代理程序必须是最新版本；过旧时 Pulka 会提示。
- 代理由 Pulka 或 PlayGuard 安装，谁先用就由谁安装；两者管理的是同一个代理。
