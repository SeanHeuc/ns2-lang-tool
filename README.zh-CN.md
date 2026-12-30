# NS2 Language Tool

[English](README.md) | [简体中文](README.zh-CN.md)

![NS2 Language Tool](assets/preview.jpg)

版本 **1.2.0 beta**。一个用于独立修改 Switch 2 系统语言和区域的 kaiHEN 自制程序，可选搭配 kaiHEN 插件，在每次 kaiHEN 启动后自动设置语言与区域。

> **注意：** 修改语言后，大多数系统 UI 不会应用新语言。但新启动的游戏和系统 applet 会使用新语言。对于 23.0.1 固件的日版主机，重启后系统语言会恢复为日语，区域会保持不变。

语言和区域是独立设置。区域只提供 5 个有效选项（日本、美洲、欧洲、澳大利亚/新西兰、东南亚），绝不写入中国或泰国区域。如果游戏不支持所选语言，会使用该区域的默认语言。

## 操作

| 按键 | 功能 |
| --- | --- |
| 十字键 ↑ / ↓ 或 左/右摇杆 | 在当前列表移动（支持长按自动连发：350ms 首延时、100ms 间隔） |
| 十字键 ← / → 或 L / ZL / R / ZR | 切换语言 / 区域栏（在自动菜单内切换选项） |
| A | 仅立即应用所选语言和区域（在菜单内执行选中项） |
| B | 重置目标 / 取消 / 返回 |
| X | 主界面：打开 `Set Lang on KaiHEN boot` 设置。确认弹窗：立即改语言，并同时打开 `Set Lang on KaiHEN boot` 设为当前目标 |
| Y | 重新读取当前设置 |
| + | 退出 |

## Set Lang on KaiHEN boot（kaiHEN 插件）

开机自动启动及软件内立即启动/停止插件需要 **kaiHEN 1.0.0 或更新版本**。插件已直接打包在 NRO 内，只需下载 `ns2-lang-tool.nro` 一个文件即可，无需手动复制插件。

两种开启方式：
- 选好语言和区域后按 **A**，在确认弹窗里按 **X**（`Apply + Boot ON`）：既立即修改当前语言/区域，又打开 `Set Lang on KaiHEN boot` 并保存这个组合。
- 在主界面按 **X** 打开 `Set Lang on KaiHEN boot` 设置，选择 **Enable / update**。

开启后插件位于 `sdmc:/kaihen/plugins/ns2-lang-auto/ns2-lang-auto.nso`，目标组合保存在 `sdmc:/switch/ns2-lang-tool/auto-lang.cfg` 且 `enabled = 1`（区域只会写 0..4）。每次 kaiHEN 完成启动后插件立即按与主程序相同的顺序写入语言（先日语再区域再目标语言的顺序）和区域并读回校验；失败最多重试 3 次，随后向 kaiHEN 上报 ready 并立即退出，不驻留进程。主界面顶部胶囊开启时显示 `Set Lang on KaiHEN boot: <已保存语言>`（例如 `Set Lang on KaiHEN boot: 简体中文`），未设置时以灰色显示 `Set Lang on KaiHEN boot: OFF`。

**默认关闭 / 未在 HB 里要求就绝不自动启动：**
- 全新安装时不会创建任何插件文件或配置目录。
- 关闭（或从未启用）时会写入 `flags/manual.flag`（并写 `toolbox.json` 的 `auto_start: false` 兼容旧版），让 kaiHEN 开机根本不拉起插件；同时配置里的 `enabled = 0`。即使手动启动插件，只要 `enabled` 不是 1 就会立即退出、绝不改任何设置。

**失败日志：** 插件打不开服务、写设置失败、读回校验不一致或配置损坏时，会把具体失败步骤和 `Result` 码写入 `sdmc:/switch/ns2-lang-tool/auto-lang.log`；在主界面按 `X` 也能直接看到这段失败摘要。运行正常或处于关闭状态时该日志会被删除、不生成。

## 调试日志

在 SD 卡创建 `sdmc:/switch/ns2-lang-tool/debug.cfg`（内容不限）后，程序会写入 `debug.log`。没有这个文件时，主程序不会创建任何日志文件或目录。插件本身永不写日志。

## 构建

要求：

- devkitPro devkitA64
- libounce 安装在 `$DEVKITPRO/libounce`，且 `$DEVKITPRO/portlibs/switch2` 带有 `-lkaihen_plugin`
- 已初始化 Git 子模块

```sh
git submodule update --init --recursive
export DEVKITPRO=$HOME/devkitpro/opt/devkitpro
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
make -j4
```

输出（插件 `.nso` 会自动构建并嵌入 NRO）：

```text
dist/ns2-lang-tool.nro
dist/ns2-lang-tool.nro.sha256
```

## 许可证

MIT。见 `LICENSE` 和 `THIRD-PARTY-NOTICES.md`。
