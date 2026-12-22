# 仙剑奇侠传四 后台不最小化

为《仙剑奇侠传四》（PAL4 RW 1.1 / `pal4_rw_11`）提供的 PAL4Plus 原生 MOD：切换后台（Alt+Tab 或点击其他窗口）时，游戏窗口不会最小化，继续留在桌面后台。

## 功能

- 当游戏失去激活（`WM_ACTIVATE` / `WA_INACTIVE`）时，拦截原版调用的 `ShowWindow(SW_SHOWMINIMIZED)`。
- 游戏原有的失焦处理（释放鼠标锁定、暂停音频、输入模式切换等）仍照常执行。
- 手动点击窗口最小化按钮仍然正常最小化。
- 切回游戏时由原版流程恢复窗口并重新激活，不改动游戏 EXE 文件，只在进程内存中临时替换主模块的 `ShowWindow` IAT 指针。

## 支持版本

- 游戏：PAL4 RW 1.1（`pal4_rw_11`）
- 宿主：PAL4Plus（MOD SDK v0.3.8 验证）

## 安装

1. 使用 PAL4Mods 管理器导入签名的 `.p4mod.zip`，或粘贴更新清单地址进行网络安装。
2. 启用本 MOD 后重启游戏即可生效。

## 更新

更新清单地址：`https://raw.githubusercontent.com/K-K-KKK/pal4-no-minimize/main/feeds/dbqw.no_minimize/update.json`

## 已测试

- 在 `F:\ceshi\仙剑4 Steam版_干净的mod整合` 中安装并启用 v1.0.0。
- 启动游戏后按 Alt+Tab 切换后台：游戏主窗口保持可见且 `IsIconic=False`（未最小化），宿主日志记录 `blocked background minimize ... cmd=2`。
- 切回游戏窗口与手动最小化流程保持原样。

## 已知限制

- 仅验证 `pal4_rw_11`（PAL4 RW 1.1）。
- 若其他 MOD 也直接替换主模块 `ShowWindow` IAT，可能互相覆盖；建议单独启用验证。

## 代码与许可

- 代码：作者 懷●尐┡蔢 原创，基于 PAL4Plus MOD SDK v0.3.8 的公开头文件与 ABI 编写。
- 分发许可：免费非商业同人分享，禁止商用；《仙剑奇侠传四》游戏本体及官方素材版权归原权利方所有。