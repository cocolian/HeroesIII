# Heroes III Complete：原版界面对照

基线是 GOG Complete 的 `Heroes3.exe` 与本地 Data 档案，以及 iPad 上的 VCMI 1.7.5。两者不是同一个程序：读取原版资源和操作补齐不等于复刻 VCMI 的额外功能。

## 原版证据与本轮实现

| 路径 | 已核对证据 | 本轮实现与差异 |
| --- | --- | --- |
| 启动与主菜单 | 本地 EXE 引用 `GamSelBk.pcx` 与五个主菜单 DEF；[VCMI 1.7.5 菜单配置](https://github.com/vcmi/vcmi/blob/1.7.5/config/mainmenu.json)给出相同资源。 | 本机有正版解出的背景时加载完整原图；无本地正版图时沿用现有背景。未重做开场视频和全部子菜单。 |
| 加载与读档 | 原版 EXE 同一函数引用 `loadbar.pcx`、`loadprog.def`。反汇编核对进度起点 `(395, 548)`、步长 18；本项目的加载背景及进度 DEF 与正版基档哈希相同。 | 启动准备、开始新局和读档经过新版加载画面。主菜单新增手动/自动存档选择，不会静默读取另一个槽；仍不兼容原版 Windows 存档或多人/战役存档目录。 |
| 场景选择 | EXE 有 `GSelPop1.pcx` 的代码引用；VCMI 配置使用 `gamselb0`、`gamselb1`。 | 启用原版背景/面板资源，选择场景时可直接选 50% 至 200% 五档；保持既有地图、地上/地下预览和阵营入口。原版排序、玩家旗帜/过滤、随机图和高级选项尚未逐项对齐。 |
| 地图对象 | 已用 iPad 上同一份正版 `Arrogance.h3m` 建立场景基线。 | 长按矿点可看归属及日产量；宝物仅显示已知的效果，未探索对象不露出。未逐个验证所有对象的遮挡、动画、可达格和交互。 |
| 英雄装备 | EXE 使用 `artifact.def`，现有原版资产的基档哈希已核对。 | 长按装备看名称和已实现的主属性、行动力或免疫，不会卸下；规则表未覆盖的效果不作为已实现显示。保留组合宝物既有流程。 |
| 事件弹窗 | EXE 多处引用 `dialgbox.def`；[VCMI 1.7.5 的陆地宝箱数据](https://github.com/vcmi/vcmi/blob/1.7.5/config/objects/rewardablePickable.json)区分三档金币／经验与直接发放宝物。 | 保留经典边框、长文本翻页和宝物图标。正式导入地图的陆地宝箱先选后发奖，未选的宝箱可随存档恢复，同格事件提示依序显示；练习图沿用原有教学规则，海上宝箱、复杂脚本／分支仍需对齐。 |

## 复现与边界

1. 在已有正版解包目录运行 `python3 scripts/prepare-gog-ui.py 'gog/<解包目录>'`。脚本只读 EXE、读取指定 LOD，白名单导出 PNG 和 SHA-256 记录到忽略目录 `gog/.reference-ui/complete/`。
2. 用 [radare2](https://book.rada.re/analysis/code_analysis.html) 只读检查上述名称的字符串引用；分析输出留在 `gog/.reference-ui/`。没有执行、修改或上传 Windows EXE，也不分发商业资源或反汇编输出。
3. `--display-preview` 覆盖启动加载画面与菜单；`--scenario-tests` 覆盖选择、读图失败和奖励确认；`--pointer-tests` 覆盖地图、装备及战斗的触屏事件。实体 iPad 上需要在相同镜头、分辨率、语言及场景下再做并排验收。

本机已统计 GOG 地图中可独立解码的 56 张 SoD 地图：115 类可交互物件、33,082 个落点。清单在本地 `gog/.reference-ui/map-class-inventory.json`。这是可用来排验收的样本范围，不是已实现率，也不包括未纳入本批统计的 RoE／AB 地图。建议先核对宝箱选择与带奖励的分支事件，再按类对照图像、触发格、阻挡、重复访问及领取条件。

## iPad 独立运行

`local.heroesiii.native` 使用包内的 GameData 和目标平台静态编译的 SDL2，无需 TestFlight、VCMI、Windows 程序或网络。两者只是验收参考，不参与运行。0.53.0 的 iPad 版在英雄界面、地图和战斗优先使用原英雄名和素材。个人签名的开发包可带少量自己购买的本地背景作为可选替换；不需要导入 VCMI 容器，不在 Git 中保存这些图，也不面向公开分发。
