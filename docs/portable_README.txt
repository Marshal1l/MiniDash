Mini Dash - Windows 原生绿色版（解压即玩）
============================================

目录结构：
  MiniDash.exe              主程序（静态 /MT 编译，零外部 DLL 依赖）
  assets\game\              只读官方资源（贴图、音效、音乐、180 个官方关卡）
  userdata\                 全部运行时玩家数据（固定保存在 exe 同级目录）
    saves\minidash_save.cfg   存档、设置、角色、成就、速通记录
    ghosts\lvl_<id>.gho       PB 幽灵回放文件
    levels\*.mdlvl            关卡编辑器自管自定义关卡（导入也会自动复制至此）

说明：
  首次启动时，程序会自动将旧版同级 minidash_save.cfg / minidash_ghosts / custom_levels
  无损迁移到 userdata\ 目录（不会覆盖已存在的较新文件）。

常用操作：
  移动：       A / D 或 左 / 右方向键
  跳跃/二段跳：空格 / W / 上方向键 / Z（按住可吸附天花板倒跑）
  角色技能：   X / Shift / C
  道具：       E（护盾）/ F（慢动作）
  练习检查点： K（放置）/ L（清除）
  快速换角色： Q（World Rush 中禁用以保持速通纯粹性）
  关卡编辑器： 主菜单按 E 进入；编辑中 Ctrl+S 自动保存、L/Tab 打开关卡库、F5 一键试玩
  重开本关：   R
  暂停/设置：  ESC 或 P
  宽屏/全屏：  F10（16:9）/ F11 或 Alt+Enter（全屏）
  调试信息：   F1

系统要求：
  Windows 10 / 11（64位），支持 OpenGL 的任意显卡。
