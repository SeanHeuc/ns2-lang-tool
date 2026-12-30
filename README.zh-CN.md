# NS2 Language Tool

[English](README.md) | [简体中文](README.zh-CN.md)

![NS2 Language Tool](assets/preview.jpg)

版本 **1.2.0 beta**。一个用于独立修改 Switch 2 系统语言和区域的 kaiHEN 自制程序，可选搭配 kaiHEN 插件，在每次 kaiHEN 启动后自动设置语言与区域。

> **注意：** 修改语言后，大多数系统 UI 不会应用新语言。但新启动的游戏和系统 applet 会使用新语言。对于 23.0.1 固件的日版主机，重启后系统语言会恢复为日语，区域会保持不变。

语言和区域是独立设置。区域只提供 5 个有效选项（日本、美洲、欧洲、澳大利亚/新西兰、东南亚），绝不写入中国或泰国区域。如果游戏不支持所选语言，会使用该区域的默认语言。

## 操作

| 按键 | 功能 |
| --- | --- |
| ↑ / ↓ | 在当前列表（或自动设置菜单）移动 |
| ← / → | 切换语言 / 区域（在菜单内也可切换选项） |
| A | 应用所选语言和区域（在菜单内执行选中项） |
| B | 重置目标 / 取消 / 返回 |
| X | 打开开机自动语言（插件）设置菜单 |
| Y | 重新读取当前设置 |
| + | 退出 |

## 开机自动语言（kaiHEN 插件）

开机自动启动及软件内立即启动/停止插件需要 **kaiHEN 1.0.0 或更新版本**。插件已直接打包在 NRO 内，只需下载 `ns2-lang-tool.nro` 一个文件即可，无需手动复制插件。

1. 在主界面选好目标语言和目标区域。
2. 按 **X** 打开自动设置菜单。
3. 选中 **Enable / update auto setting**，按 **A** 确认。

启用后程序会把内置插件安装到 `sdmc:/kaihen/plugins/ns2-lang-auto/ns2-lang-auto.nso`，并把保存的语言/区域写入 `sdmc:/switch/ns2-lang-tool/auto-lang.cfg`（区域只会写入 0..4）。之后每次 kaiHEN 完成启动都会自动拉起该插件：插件读取配置，按与主程序相同的顺序通过 `set:sys` 写入区域和语言，随后休眠待机——不占用 CPU，也不写任何日志。在软件里启用时还会立即启动（或重启）插件一次，因此不必先重启主机就能生效。

关闭时按 **X** 选择 **Disable auto at boot**：会创建 `flags/manual.flag`（并写入带 `auto_start: false` 的 `toolbox.json` 以兼容旧版），同时停止正在运行的插件。关闭不会删除你的配置文件。

上述插件目录和 `auto-lang.cfg` 只会在你主动启用该功能时创建，默认不会生成任何文件夹或配置。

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
