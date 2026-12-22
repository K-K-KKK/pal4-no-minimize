## 首个版本

- 新增 `dbqw.no_minimize`：`WM_ACTIVATE(WA_INACTIVE)` 期间拦截原版 `ShowWindow(SW_SHOWMINIMIZED)`，切换后台时窗口不再最小化。
- 保留游戏原有失焦处理与手动最小化功能。
- 支持 PAL4 RW 1.1（`pal4_rw_11`），PAL4Plus MOD SDK v0.3.8 实测通过。