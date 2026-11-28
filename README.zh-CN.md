# NS2 Language Tool

[English](README.md) | [简体中文](README.zh-CN.md)

![NS2 Language Tool](assets/preview.jpg)

版本 **1.0 beta**。一个用于独立修改 Switch 2 系统语言和区域的 kaiHEN 自制程序。

> **注意：** 修改语言后，大多数系统 UI 不会应用新语言。但新启动的游戏和系统 applet 会使用新语言。对于 23.0.1 固件的日版主机，重启后系统语言会恢复为日语，区域会保持不变。

语言和区域是独立设置。如果游戏不支持所选语言，会使用该区域的默认语言。

## 操作

| 按键 | 功能 |
| --- | --- |
| ↑ / ↓ | 在当前列表移动 |
| ← / → | 切换语言 / 区域 |
| A | 应用所选语言和区域 |
| B | 重置目标 / 取消 |
| Y | 重新读取当前设置 |
| + | 退出 |

## 调试日志

在 SD 卡创建 `sdmc:/switch/ns2-lang-tool/debug.cfg`（内容不限）后，程序会写入 `debug.log`。没有这个文件时，不会创建任何日志文件或目录。

## 构建

要求：

- devkitPro devkitA64
- libounce 安装在 `$DEVKITPRO/libounce`
- 已初始化 Git 子模块

```sh
git submodule update --init --recursive
export DEVKITPRO=$HOME/devkitpro/opt/devkitpro
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
make -j4
```

输出：

```text
dist/ns2-lang-tool.nro
dist/ns2-lang-tool.nro.sha256
```

## 许可证

MIT。见 `LICENSE` 和 `THIRD-PARTY-NOTICES.md`。
