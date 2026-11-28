# iPad mini：以 VCMI 1.7.5 对照 Heroes III

对照对象是 iPad mini 上安装的 VCMI 1.7.5 + GOG Heroes III Complete。VCMI 不是 1999 年 Windows 引擎；比较时要区分经典资源、VCMI 的移动端操作和本项目的规则。GOG 安装包、原图、转换出的场景与预览图均只用作本地资料，不放进 Git。

## 本轮对齐

| 场景 | 行为 |
| --- | --- |
| 冒险地图 | 点按保持选路、再次点按行军；单指拖动平移。长按显示已探索对象的名称或地形，松开关闭，不规划路线或访问；不会显示迷雾后的对象。双指在地图内起手才缩放，手指中点下的地图位置尽量保持不变，地图边缘仍受相机约束。 |
| 城镇 | 点按建筑保持原有服务入口。长按现有建筑命中区域会显示建筑名和说明，不会打开招募或建造；长按军队显示基础属性。已选来源后的长按目标拆分是本项目保留的快捷操作。 |
| 战斗 | 长按生物画面或数量牌显示兵种、当前数量和基础属性，松开不会攻击或移动。点按敌军及轻微手指漂移仍按原先命中处理。长按在选取法术目标时优先取消。 |
| 列表/事件 | 地图列表与多页访问说明可上下滑动翻页；滑过按钮或地图卡片不等于点击。 |
| 画面 | iPad 新配置默认用经典像素，不默认用本项目高清重绘；已有设置不覆盖，系统选项可切换。Mac 原默认不变。 |

长按约 550 ms。这是本项目取值，不是对 VCMI 的实测标定。行为依据：[VCMI iOS 操作说明](https://vcmi.eu/players/Installation_iOS/#game-controls)。

## 用同一张正版地图对照

将已购买的 GOG 离线安装包解出的地图留在 `gog/`，不运行 Windows 安装程序。以下示例用 GOG 附带的 SoD 格式地图 *Arrogance*；转换器不将不支持的格式伪装为该地图。需要项目已有的 `build/h3mtxt/src/h3mtxt/h3mtxt` 解码器。

```sh
scenario=$(python3 scripts/prepare-gog-reference.py 'gog/<解包目录>/Maps/Arrogance.h3m')
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
  build/native/HeroesIII.app/Contents/MacOS/HeroesIII \
  --data-root "$PWD" --reference-preview "$scenario" gog/.reference-screens/arrogance
```

生成经典像素模式下的冒险地图、己方城镇和起始层战斗预览（后两者需地图中存在对应对象）；`reference.json` 记录原图哈希、大小、英雄/战斗坐标。战斗为从原图抽取的预览局面，不冒充走图遇敌实测。生成预览不会读写正常游戏存档。在 VCMI 中进入同名地图，在相同起始阵营、难度、视口下再对照。随机起始英雄、随机地图对象和 AI 时序仍可能不同。

## 验收边界

- Mac 原生程序的 `--pointer-tests` 使用 iPad mini 尺寸和 SDL 触屏事件，包括长按、抬手取消、敌军数量牌、地图缩放锚点、滑动与点击的区分；不是实体机手势实测。
- 已保留后续需要验证的内容：VCMI 实机镜头和按钮位置、建筑与战斗画面的逐像素对照、战役与 AI 行为。通过本轮测试不代表全量原版一致。
