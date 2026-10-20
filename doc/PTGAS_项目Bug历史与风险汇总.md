# PTGAS 项目 Bug 历史与风险汇总

> **本文档用途**：供后续分析本项目问题的 AI（或开发者）快速了解本项目**曾经出过哪些 bug、根因是什么、如何修复的**，并基于当前代码结构推导出**未来最可能复发的 bug**，避免重复排查、重复踩坑。
>
> **数据来源**：`Saved/Crashes`（25 个崩溃记录）、`Saved/Logs`（日志及备份）、git 提交历史（21 个提交）、C++ 源码（`Source/PTGAS`）、TypeScript 源码（`TypeScript/`）、配置文件（`Config/`）、**项目作者实战问题总结（第 6 章，编号 #1~#17，已逐一核对代码证据）**。
>
> **最后更新**：2026-08-30（新增 BUG-11：Puerts mixin 覆盖带参数的 BlueprintImplementableEvent（`K2_OnEndAbility(bool)`）导致 GA_Dash 崩溃）

---

## 1. 项目概况

| 项 | 内容 |
|---|---|
| 引擎 | Unreal Engine **5.3.2**（`K:/Epic Games/UE_5.3`，崩溃记录确认 `Engine Version: 5.3.2-29314046+++UE5+Release-5.3`）。注意：项目所在磁盘目录名为 `UE5.6.1_projects`，**只是项目收纳目录名，与引擎版本无关**（见 BUG-04） |
| 脚本方案 | **Puerts 1.0.5**（TypeScript + V8），`tsc --watch` 编译到 `Content/JavaScript` |
| 游戏框架 | **GAS**（Gameplay Ability System，自带 C++ 扩展） |
| 架构模式 | C++ 原生类 → TS 类 `@mixin` 混入 → 蓝图类继承（PlayerController 已重构为 C++→TS→蓝图，见 BUG-01） |
| 内容 | MOBA 式第三人称 Demo：Shinbi 角色、普攻（Melee）、回血（HPRegen）、被动回复、敌人 AI（行为树）、UMG UI |

### 关键目录
- `Source/PTGAS/`：C++（BaseCharacter、BasePlayerController、BaseAttributeSet、BaseGameplayAbility、LfAnimNotify_Script、GAS_GameInstance）
- `TypeScript/`：TS 源码（MainGame.ts 是入口，集中 import 所有蓝图 TS 类；mixin.ts 是混入装饰器）
- `Content/JavaScript/`：tsc 编译输出（Puerts 实际加载）
- `Saved/Crashes/`：崩溃记录（每个文件夹含 CrashContext.runtime-xml + 崩溃前日志）
- `Saved/Logs/`：运行日志（启动时会轮转备份为 `*-backup-*.log`）

---

## 2. 崩溃/Bug 统计总览

`Saved/Crashes` 中 **25 次崩溃记录**，时间集中在 **2026-08-06 ~ 2026-08-09**，8-10 提交 5584c20 后停止。

| 崩溃类型 | 次数 | 时间段 | 状态 |
|---|---|---|---|
| `EXCEPTION_ACCESS_VIOLATION writing 0x30`（启动加载地图崩溃） | ~17 | 8/6~8/9 反复出现 | ✅ 8/10 已修复（5584c20） |
| `UAssetEditorSubsystem::OpenEditorForAsset`（打开蓝图编辑器崩溃） | 4 | 8/7、8/9 | ✅ 同根因，已修复 |
| `AsyncCompilationHelpers::FinishCompilation` / `FShaderCompilingManager::BlockOnShaderMapCompletion`（着色器编译卡死/崩溃） | 3 | 8/9 18:14~18:21（同一会话连崩 3 次） | ⚠️ 未根治（SM6 相关，见 BUG-03） |

日志中还反复出现（非崩溃但属异常）：
- `Failed to bind native function BP_PlayerController_C.Melee / HPRegen`（函数绑定失败）
- `VerifyImport: Failed to load package for import object '...BP_PlayerController'`（引用包加载失败）
- `Asset has been saved with empty engine version`（引擎版本字段为空的资产，每个启动日志都有 5 个，见 BUG-04）
- `Failed to compile Material for platform PCD3D_SM6, Default Material will be used in game`（材质编译失败）
- `SpawnActor failed because no class was specified`
- `LogD3D12RHI: Cannot end block when stack is empty`
- `UEnhancedInputDeveloperSettings::bEnableWorldSubsystem is false`

---

## 3. 已发生 Bug 详表

### BUG-01【最高危·已修复】启动加载地图时崩溃：EXCEPTION_ACCESS_VIOLATION writing 0x30

- **症状**：编辑器启动 → 引擎初始化完成 → 加载 `Main_Map.umap` → 崩溃。日志最后一行是 `Leaving FEngineLoop::Init()` / `MAP LOAD FILE=...Main_Map.umap`，随后 `Fatal error! Unhandled Exception: EXCEPTION_ACCESS_VIOLATION writing address 0x0000000000000030`（空指针写，崩溃栈全在 CoreUObject）。
- **触发时机**：每次启动编辑器（PIE 前即崩）；8/7、8/9 两天密集复现 ~17 次。
- **根因**：旧架构下 `BP_PlayerController.ts` 使用 `@mixin("/Game/BluePrints/Character/Player/BP_PlayerController.BP_PlayerController_C")` —— **TS 直接混入蓝图类本身**。TS 模块加载时 `UE.Class.Load()` 加载蓝图类并 `blueprint.mixin()` 修改它；而蓝图类在编辑器启动/地图加载时正在被加载/编译，形成**蓝图类加载重入**，触发 CoreUObject 崩溃。
- **修复**（提交 `5584c20`，2026-08-10）：
  - 新增 C++ 类 `ABasePlayerController`（`BasePlayerController.h/.cpp`），定义 `UFUNCTION(BlueprintNativeEvent) void Melee(); / HPRegen();` 及空默认实现。
  - TS 改为 `@mixin("/Script/PTGAS.BasePlayerController")` —— **混入 C++ 类**，蓝图 `BP_PlayerController` 只做继承（不参与 mixin）。
  - 架构变为：`C++ 原生类 → TS mixin 重载 BlueprintNativeEvent → 蓝图继承`，TS 逻辑不再依赖蓝图类的加载时序。
- **经验教训**：**永远不要对蓝图类自身做 blueprint.mixin**（循环依赖）。混入目标必须是 C++ 类；蓝图只作为 C++ 类的子类存在。
- **作者确认**（实战经验 #16-原因十一）："给蓝图资产（.uasset）做 mixin 会引发不可避免的物理崩溃"，采用"重构架构：mixin→C++，蓝图再继承"后成功解决 —— 与本条根因分析一致，可作为结论引用。

### BUG-02【已修复·同根因】打开 BP_PlayerController 蓝图编辑器崩溃

- **症状**：日志显示 `LogAssetEditorSubsystem: Opening Asset editor for Blueprint /Game/BluePrints/Character/Player/BP_PlayerController.BP_PlayerController` 后崩溃（4 次）；另有 `LogStall: Stall detector 'UAssetEditorSubsystem::OpenEditorForAsset' exceeded budget of 2.000000s`（卡死 2 秒以上）。
- **根因**：与 BUG-01 相同 —— 打开蓝图编辑器会重新编译/加载蓝图类，触发 mixin 对蓝图类的重入修改。
- **修复**：同 5584c20。

### BUG-03【未根治】着色器编译崩溃/卡死（SM6）

- **症状**：`AsyncCompilationHelpers::FinishCompilation` / `FShaderCompilingManager::BlockOnShaderMapCompletion` 崩溃或 Stall（8/9 18:14~18:21 连崩 3 次）；伴随 `M_Mannequin.uasset: Failed to compile Material for platform PCD3D_SM6, Default Material will be used in game`。
- **背景**：`DefaultEngine.ini` 中 `D3D12TargetedShaderFormats` 已从 `PCD3D_SM5` 改为 `PCD3D_SM6`；本机 GPU 为 **Intel Iris Xe 集显**（日志 `LogInit` 行确认），SM6 在集显/驱动上支持不佳；同时部分资产引擎版本字段为空（BUG-04）。SM6 编译 + 集显 + 版本字段为空资产的组合易触发引擎编译管线崩溃/材质编译失败。
- **风险**：清理 Shader 缓存、换显卡/驱动、升级引擎后**可能复发**。排查优先级低于 BUG-01，但遇到"打开项目卡在编译着色器"时优先怀疑此点。
- **缓解建议**：`-SM5` 命令行参数、清理 `Intermediate/ShaderAutogen` 与 DDC、确认显卡驱动支持 SM6。

### BUG-04【澄清·环境事实】引擎版本确认：项目基于 UE 5.3.2，无版本迁移问题

> ⚠️ 本文档早期版本曾误判为"5.3 → 5.6.1 迁移不完整"，经核对崩溃记录（CrashContext 的 `EngineVersion`、日志 `Base Directory`）后纠正：**项目全程使用 UE 5.3.2**，以下现象均为 5.3 环境的正常表现，不属于 bug。

- 引擎：`5.3.2-29314046+++UE5+Release-5.3`，安装于 `K:/Epic Games/UE_5.3/`（崩溃日志 `Base Directory: K:/Epic Games/UE_5.3/Engine/Binaries/Win64/`）。
- `PTGAS.uproject` 的 `"EngineAssociation": "5.3"` **正确**，无需修改。
- 项目所在磁盘目录名 `K:\UE5.6.1_projects\` 仅为项目收纳目录，**不代表引擎版本**（勿再据此推断引擎版本）。
- Puerts 插件构建时的 warning：`Referenced directory 'K:\Epic Games\UE_5.3\Engine\Source\Programs\UnrealHeaderTool\Public' does not exist` —— 插件 Build.cs 引用的是**源码版引擎**的 UHT 目录，而本机是**安装版引擎**（`LogInit: Installed Engine Build: 1`），该目录天然不存在，属正常 warning，不是版本残留。
- `Running Python start-up script 'K:/Epic Games/UE_5.3/Engine/Plugins/...'` —— 5.3 引擎自身的启动脚本，正常。
- **资产 `Asset has been saved with empty engine version`**（Shinbi 网格/动画、UI 材质/图标等 5 个固定资产）：资产由更早的引擎/商城资源（ParagonShinbi 为 Epic 商城资产）保存，引擎版本字段为空 —— 加载可用但"may be incompatible"。**这是唯一值得留意的环境事实**：若相关资产出现渲染/动画异常，优先考虑在 5.3 中重新保存/重导这些资产。

### BUG-05【已发生·注意】蓝图函数绑定失败

- 日志：`LogClass: Warning: Failed to bind native function BP_PlayerController_C.Melee` / `...HPRegen`（8/9 15:50，重构进行中）。
- **根因**：C++ 侧新增/修改 UFUNCTION 后，**蓝图资产未重新保存**，蓝图事件图中引用旧函数签名 → 绑定失败。运行时调用这些函数会静默无效或报错。
- **经验**：改 C++ UFUNCTION 签名/名字后，必须**打开蓝图重新链接节点并保存**；否则 `Failed to bind native function` 警告出现，功能表现为"点了没反应"。

### BUG-06【已发生·注意】资产引用加载失败

- 日志：`BP_Player.uasset: VerifyImport: Failed to load package for import object 'Package /Game/BluePrints/Character/Player/BP_PlayerController'`（每次启动都有，直到 5584c20 修复）。
- **根因**：BP_Player 蓝图引用了 BP_PlayerController 包，而该包加载失败/顺序错乱（与 BUG-01 的 mixin 重入相关）。
- **经验**：此警告 + 崩溃的组合 = "蓝图互相引用 + 启动加载时序"问题。排查方向：谁在 TS 加载期 `Class.Load` 了谁。

### BUG-07【已发生】SpawnActor 未指定类

- 日志：`LogSpawn: Warning: SpawnActor failed because no class was specified`。
- **根因**：某处 SpawnActor 的 Class 参数为 null（8/9 15:50 会话）。TS 侧 `UE.Class.Load` 路径写错或资源未找到时会得到 null 而不报错。
- **经验**：TS 里 `UE.Class.Load("/Game/...X.X_C")` 路径错一个字符 = null + 静默失败。新增/移动资产后检查所有硬编码资产路径。

### BUG-08【配置问题】DefaultInput.ini 非标准语法

- 提交 5584c20 在 `Config/DefaultInput.ini` 中新增了 `++ActionMappings=...` / `++AxisMappings=...`（**双加号前缀**）。UE 配置系统合法前缀是单 `+`（追加）或 `-`（删除），`++` 非标准，可能导致解析异常/映射未生效或重复。
- 且这些是**旧版输入映射**（ActionMappings），而项目实际使用 **Enhanced Input**（`IMC_Default`、`EnhancedInputLocalPlayerSubsystem`）——两套输入并存，行为易混淆（跳跃键冲突等）。
- **建议**：要么删掉这批 legacy 映射，要么改成标准 `+` 前缀；确认 Enhanced Input 配置 `UEnhancedInputDeveloperSettings::bEnableWorldSubsystem`（当前为 false，警告 `The world subsystem will not be created`）。

### BUG-09【环境/驱动类警告】非致命但持续出现

- `LogD3D12RHI: Cannot end block when stack is empty`（D3D12 RHI，疑似驱动/引擎组合问题）。
- `LogChaos: FPhysicsSolverBase::AsyncDt:-1.000000`（物理时间步异常，瞬态）。
- `Failed to load 'aqProf.dll' / 'VtuneApi.dll' / 'WinPixGpuCapturer.dll'`（缺性能工具，无碍）。
- `LogEOSSDK` 大量网络请求（EOS 默认开启，可忽略）。
- 这些不是本项目代码 bug，但排查崩溃时勿被干扰。

### BUG-10【已发生·已修复】TS2430：蓝图变量与 TS 字段重名冲突（R4 首次实际触发）

- **症状**：TS 编译报错
  ```
  error TS2430: Interface 'BP_Player' incorrectly extends interface 'BP_Player_C'.
    Types of property 'BP_PlayerController' are incompatible.
      Type 'BP_PlayerController' is missing the following properties from type 'BP_PlayerController_C':
        UberGraphFrame, ExecuteUbergraph_BP_PlayerController, InpActEvt_LeftMouseButton_K2Node_InputKeyEvent_0,
        InpActEvt_One_K2Node_InputKeyEvent_1, __tid_BP_PlayerController_C_0__
  ```
  报错位置：`TypeScript/Blueprints/Character/Player/BP_Player.ts:24`（`interface BP_Player extends ...BP_Player_C`）。
- **触发时机**：PlayerController 重构（C++→TS mixin→蓝图继承，提交 5584c20）后，PuerTS 重新生成 `Typing/ue/ue_bp.d.ts` 时。**手写的 `BP_Player.ts` 本身未改动**，是生成的声明变了才炸。
- **根因**：`BP_Player` 蓝图里存在一个**同名变量 `BP_PlayerController`**（类型为蓝图类 `BP_PlayerController`）。PuerTS 据此在生成的 `BP_Player_C` 中声明 `BP_PlayerController: BP_PlayerController_C`（蓝图子类接口，带 `UberGraphFrame`/`ExecuteUbergraph`/`InpActEvt_*`/`__tid` 等蓝图生成成员，见 `ue_bp.d.ts:293`、`:1151-1163`）。而 TS 侧 `BP_Player.ts:32` 把同名属性声明为 **TS mixin 接口 `BP_PlayerController`**（`BP_PlayerController.ts:19` 仅 `extends UE.BasePlayerController`，即 C++ 基类）。两者结构不兼容 → 接口继承校验失败（TS2430）。
- **修复**：**删除 `BP_Player` 蓝图中的同名变量 `BP_PlayerController`**，并重新生成 PuerTS 类型声明，让 `ue_bp.d.ts` 里 `BP_Player_C` 不再生成该属性。运行时该值由 `BP_Player.ts:45` 的 `GetPlayerController(...) as BP_PlayerController` 提供，蓝图变量本就不需要。
- **经验**：mixin 架构下 **TS 类里声明的字段（`MainUI`、`BP_PlayerController`、`CameraStartLocation` 等）不能在蓝图里再建同名变量**——两者类型来源不同（TS 注入 vs 蓝图类型系统），同名必冲突。`BP_Player.ts:33` 注释"一定要删除蓝图中对应变量"即此经验；本条目为 R4 的首次实际复现（2026-08-25）。

### BUG-11【已修复】Puerts mixin 覆盖带参数的 BlueprintImplementableEvent 导致崩溃（GA_Dash）

- **症状**：PIE 中激活冲刺技能（Dash），使用约 1.5 秒（蒙太奇播完）后崩溃：`EXCEPTION_ACCESS_VIOLATION writing address 0x0000000000000001`，崩溃栈进入 `UnrealEditor-GameplayAbilities`（GAS）模块，上方为 Puerts `FastCall` / V8 调用。若把 `PlayDashMontage()` 整段注释（蒙太奇不播、不触发结束），则改为**第二次点击任意技能**（HPRegen 或 Dash）时崩溃，崩溃栈为 GAS 深层 `TryActivateAbility` 激活路径。崩溃后 `GA_Dash` 蓝图文件损坏，需删除重建。
- **触发时机**：
  - 取消注释蒙太奇 → 激活 Dash → 约 1.5s（蒙太奇播放完成 → `OnCompleted → K2_EndAbility → EndAbility → K2_OnEndAbility`）崩溃；
  - 注释蒙太奇 → 激活 Dash 一次（能力永不自闭）→ 再激活 HPRegen 或 Dash → 崩溃（zombie 能力污染下一次激活）。
- **根因**：`GA_Dash.ts` 中重写了**带参数的 BlueprintImplementableEvent `K2_OnEndAbility(bWasCancelled: boolean)`**。Puerts 的 `blueprint.mixin` 并不是"用 TS 替换蓝图事件"，而是**劫持原 UFunction**（标记 `FUNC_Native`、native 函数改为 `execCallMixin`）。当 C++（GAS 引擎内部 `EndAbility`）按蓝图字节码调用这个带参事件时，`FFunctionTranslator::CallJs` 的参数搬运循环会为 `Stack.Step(...)` 的参数槽写入值，但参数目标地址被错误计算成接近 null 的地址 → 写 `0x1` → AV 崩溃。崩溃发生在 JS 方法体执行**之前**（栈中 JsEnv 下方没有方法帧），所以**即使是空实现也会崩**。无参覆盖（如 `K2_ActivateAbility`）不进入参数搬运循环，故安全。也可能是GA_Dash蓝图中没有在节点图激活对应函数，然后想在TS侧重写该函数，就会触发空指针错误。
  - 引擎侧完整调用链：`AbilityTask_PlayMontageAndWait.cpp` 的 `OnMontageEnded → OnCompleted.Broadcast()` → `GA_Dash.ts` 绑定的 `() => this.K2_EndAbility()` → `GameplayAbility.cpp` 的 `K2_EndAbility` → `EndAbility` → `K2_OnEndAbility(bWasCancelled)` 调度 → 触发被 mixin 劫持的 UFunction。
- **修复**：
  - 删除 `GA_Dash.ts` 中 `K2_OnEndAbility(bWasCancelled)` 的空实现（保留注释即可）。能力结束逻辑已由 4 个蒙太奇 delegate 直接绑定 `K2_EndAbility()` 完成。
  - 删除损坏的 `GA_Dash` 蓝图并重建（父类 `BP_GameplayAbility`、`AbilityTags=Ability.Dash`、`Cost=GE_Dash_Cost`、`Cooldown=GE_Dash_CD`、`InstancedPerActor`）。
  - 蓝图中再托一遍OnEndAbility红色节点，然后在TS侧写对应逻辑
- **经验教训**：
  1. **不要用 mixin 覆盖"带参数 + 由 C++ 引擎内部回调"的 BlueprintImplementableEvent**（`K2_OnEndAbility(bool)`、`ReceiveTick(float)` 等）；无参事件 / `BlueprintNativeEvent`（`K2_ActivateAbility`、`Melee`）可覆盖。
  2. "TS 可以直接重写，相当于把蓝图事件用 TS 代替"对**无参**事件成立，但对**带参**事件不成立：mixin 是劫持而非替换，参数搬运在 JS 执行前就写坏了内存。
  3. 蒙太奇任务的结束回调直接绑 `K2_EndAbility()` 即可，不要额外重写 `K2_OnEndAbility`。
  4. 能力不自闭（无蒙太奇也不 End）会残留 zombie 能力，毒化下一次激活。
  5. 有些蓝图事件或者函数需要在蓝图侧激活，TS侧才可以使用K2系列对应函数。
- **源码定位**：
  - `Plugins/Puerts/Source/JsEnv/Private/JSGeneratedClass.cpp:192`（`Mixin`）、`:265-267`（劫持：`FunctionFlags |= FUNC_Native` + `SetNativeFunc(&execCallMixin)`）
  - `Plugins/Puerts/Source/JsEnv/Private/JSGeneratedFunction.cpp:29`（`execCallMixin`）
  - `Plugins/Puerts/Source/JsEnv/Private/JsEnvImpl.cpp:2233`（`InvokeMixinMethod`）
  - `Plugins/Puerts/Source/JsEnv/Private/FunctionTranslator.cpp:488`（`CallJs`）、`:511-558`（参数搬运循环，崩溃点）
  - `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/Abilities/Tasks/AbilityTask_PlayMontageAndWait.cpp:78`（`OnMontageEnded → OnCompleted`）
  - `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/Private/Abilities/GameplayAbility.cpp:618`（`EndAbility`）、`:635`（`K2_OnEndAbility` 调用）、`:1211`（`K2_EndAbility`）
- **关联**：与 R14（ReceiveTick 高频 BlueprintImplementableEvent 崩溃）同族 —— 都是 **mixin 覆盖特定形态的 BlueprintImplementableEvent 会崩**，本条为"带参数"形态的首次确认。

---

## 4. 基于当前代码推导的【未来高危 bug 清单】

> 以下基于 5584c20 之后的代码现状分析。**按风险从高到低排列**，后续 AI 遇到问题时优先对照本清单。

### R1【最高危】其他蓝图 mixin 未重构 —— BUG-01 的崩溃模式可能复发

5584c20 **只修复了 BP_PlayerController**。以下文件仍在 **mixin 蓝图类自身**（旧架构）：
- `TypeScript/Blueprints/Character/BP_BaseCharacter.ts`：`@mixin("/Game/BluePrints/Character/BP_BaseCharacter.BP_BaseCharacter_C")`
- `TypeScript/Blueprints/Character/Player/BP_Player.ts`：`@mixin("/Game/BluePrints/Character/Player/BP_Player.BP_Player_C")`（且 TS 类继承 `BP_BaseCharacter`）
- `TypeScript/Blueprints/Ability/_00Melee/GA_Melee.ts`、`_01HPRegen/GA_HPRegen.ts`、`GC_HPRegen.ts`、`BP_GameplayAbility.ts`、`BaseAbility/GA_BaseResponse.ts`：全部 `@mixin(蓝图类路径)`
- 敌人侧：`BP_Enemy.ts`、`BP_AIController.ts`、`UMG_EnemyBar.ts`、`BTT_*`、UI 类 `UMG_*`

**为什么现在没崩**：PlayerController 曾是最先触发加载重入的类；其余类在编辑器当前会话中可能未重编译或加载顺序不同。但**一旦涉及这些蓝图类的重编译/重保存/内容迁移，或引擎/Puerts 版本变动导致加载顺序改变，同样的 AV 0x30 崩溃会以不同蓝图类为入口复发**。
**建议**：逐步将 mixin 目标改为 C++ 类（参照 ABasePlayerController 模式）；至少在新增/修改这些蓝图后手动重启编辑器验证。

### R2【高危】`objectTakeByNative = true` 的对象生命周期风险

`mixin.ts` 默认 `objectTakeByNative = true`（对象销毁由原生端管理）。TS 侧若长期缓存这些对象引用（如 `BP_Player.BP_PlayerController.MainUI`、`ABP_Sinbi` 动画蓝图引用），原生端销毁对象（切关卡、角色死亡重生、UI 销毁）后 TS 引用悬垂，访问即崩溃或静默错乱。
**检查点**：UMG_MainUI 等 UI 对象在关卡切换/重建时的生命周期；`this.ABP_Sinbi` 在死亡后是否仍被访问。

### R3【高危】UI 初始化顺序依赖

`BP_Player.ts InitAbility()` 中：
```ts
this.BP_PlayerController.MainUI.AbilitySlots.GetRef(i).InitInfo(...)
```
依赖链：`BP_PlayerController.ReceiveBeginPlay` 创建 MainUI → `BP_Player.ReceiveBeginPlay` 读取它。**两个 BeginPlay 的执行顺序不受保证**（Controller 与 Pawn 的 BeginPlay 顺序依赖 Possess 时机）。当前代码有 `if(this.BP_PlayerController && this.BP_PlayerController.MainUI ...)` 保护，但 `GetRef(i)` 越界或返回 null 时 `InitInfo` 仍会空调用。
**症状预判**：技能栏图标偶尔不显示/不初始化、启动顺序变化后 UI 空白。

### R4【中危·已实际触发】蓝图变量与 TS 字段重名冲突

`BP_Player.ts` 第 33 行注释：`//一定要删除蓝图中对应变量`（BP_PlayerController 变量）。TS mixin 类中声明的字段（`MainUI`、`BP_PlayerController`、`CameraStartLocation`、`Move_Rotator`、`ABP_Sinbi` 等）若与蓝图中的同名变量并存，`useDefineForClassFields: false` 时行为取决于 Puerts mixin 的字段合并规则——**同名字段会互相覆盖**，表现为"蓝图里设的值丢了"或"TS 里是 undefined"；若蓝图变量是蓝图类型，还会因生成声明类型不兼容触发 **TS2430 编译错误**。
**检查点**：删除蓝图中与 TS 字段同名的变量（按注释执行）；新增 TS 字段时不要在蓝图里再建同名变量。**2026-08-25 已首次实际触发（见 BUG-10）**。

### R5【中危】时间轴回调函数名硬编码

`BP_Player.ts`：`LookCameraLine__UpdateFunc()` 注释"千万不要打错字"。这是 **UMG/蓝图时间轴（Timeline）生成的回调名**，TS 方法名必须与蓝图 Timeline 绑定名完全一致。改名/重建 Timeline 后回调静默失效 → "镜头缓动不动了"。
**经验**：这类"蓝图生成名"（`XXX__UpdateFunc`、`XXX_Time_E2604BD3...`）是脆弱耦合点，改动蓝图 Timeline 后必须同步改 TS。

### R6【中危】硬编码字符串路径/标签

- 资产路径：`UE.Class.Load("/Game/BluePrints/...")` 遍布各 TS 文件（MainGame.ts、BP_Player.ts、GA_Melee.ts 等）。**路径错误 = null = 静默失败**（已发生 BUG-07）。
- `UE.GameplayTag("Ability.Melee")`、`new UE.GameplayAttribute("HP","/Script/PTGAS.BaseAttributeSet:HP",null)`：C++ 属性改名/删除后此处不报编译错，运行期技能/UI 失效。
- **建议**：资产移动/重命名后全项目 grep 路径；C++ 属性变更后同步改 TS 字符串。

### R7【中危】MainGame.ts 手动 import 与 FileWatcher 追加机制

- `MainGame.ts` 手动集中 import 全部 18 个蓝图 TS 文件，**顺序敏感**（BP_BaseCharacter 必须先于 BP_Player；各 GA 必须先于使用方）。
- `FileWatcher.ts` 用 chokidar 监听 `TypeScript/Blueprints` 并在 MainGame.ts **末尾追加** import。新文件若依赖顺序在前的类，追加到末尾可能破坏初始化顺序；watcher 误触发/重复追加会产生重复 import（有去重检查，但 append 竞态存在）。
- **症状预判**：新增蓝图 TS 后"某个类没生效/报 undefined"，先查 MainGame.ts 的 import 顺序。

### R8【中危】动态 FCall 调用无防护

`MainGame.ts`：`GameInstance.FCall.Bind((FunctionName, Uobject) => (Uobject as any)[FunctionName]())` —— 函数名拼错、对象已销毁、函数不存在时**直接抛 JS 异常**，可能中断 Puerts 执行链（表现为后续逻辑全部失效）。排查"功能突然全没反应"时先看 Puerts 输出是否有未捕获异常。

### R9【中危】GAS 提交/激活未检查返回值

- `GA_Melee.ts K2_ActivateAbility()`：`this.K2_CommitAbility()` 返回值未检查（资源不足时仍继续播放动画/绑定事件）。
- `BP_BaseCharacter.ActivateAbility`：`TryActivateAbilitiesByTag` 返回值未检查；`this.Dead` 判断依赖蓝图变量同步。
- 多技能同时激活、冷却/资源不足时可能出现"动画播了但没伤害"。

### R10【低危】数值运算除零/初始值

`BP_Player.ts`：`Value / GetFloatAttribute...(MaxHP)` —— 若 Max 属性为 0（未初始化 AttributeSet 或初始化顺序问题），结果为 Infinity/NaN，进度条异常。
**检查点**：BaseAttributeSet 构造函数中必须给 Max* 设非零初值（确认 `BaseAttributeSet.cpp` 已设置）。

### R11【低危】Puerts 1.0.5 与 UE 5.3.2 的兼容性

Puerts 1.0.5 相对较旧（插件 Build.cs 引用源码版 UHT 目录，在安装版引擎下会有一条正常 warning，见 BUG-04）。升级引擎/换 Puerts 版本后，`Typing/ue` 生成类型与运行时不一致会导致 TS 编译通过但运行时报"属性不存在"。
**检查点**：`Typing/ue` 目录由 PuertsEditor 生成，改动 C++ 后需重新生成类型（ts_file_versions_info.json 存在说明用过该机制）；若类型过期，先重新生成再编译 TS。

### R12【中危】mixin 实例的字段初始化器不执行（作者经验 #13）

mixin 模式下实例由 **UE 引擎创建**（不是 JS 的 `new`）：TS 构造函数不会被调用、**字段初始化器（`= false`、`= null`）不会执行**。因此 `ABP_Sinbi`、`Dead`、`MainUI` 等字段在 `ReceiveBeginPlay` 之前是 **undefined** 而非声明的默认值。
- 后果：BeginPlay 前访问字段 = undefined 报错；依赖字段默认值的逻辑全部失效；"蓝图中没定义、只在 TS 里初始化"的字段可能永远是 undefined。
- 对策：所有字段在 `ReceiveBeginPlay`/`BaseInit()` 中显式赋值；访问前判空并写在 `{}` 内（作者经验 #10.3）。

### R13【中危】动画蓝图未挂载时 GetAnimInstance() 返回 null（作者经验 #12）

`BP_BaseCharacter.BaseInit()` 无条件执行 `this.ABP_Sinbi = this.Mesh.GetAnimInstance()`。Player 蓝图挂了 ABP_Sinbi，但 **Enemy 蓝图没有挂**，却同样走到 Base 的逻辑 → `ABP_Sinbi` 为 null，死亡时 `ABP_Sinbi.Dead = true` 空引用崩溃/失效。
- 对策：BaseInit 中判空后再使用；或给 Enemy 蓝图挂上动画蓝图；基类逻辑不应假设子类一定配置了某资源。

### R14【中危】ReceiveTick 等高频事件 + super 会崩溃（作者经验 #10.4，代码有注释证据）

`BP_Enemy.ts` 第 57-58 行注释：`//ReceiveTick(DeltaSeconds: number) {`、`//super.ReceiveTick(DeltaSeconds);这段导致了崩溃` —— **Puerts 的 blueprint.mixin 对 ReceiveTick 这类高频调用的 BlueprintImplementableEvent 支持不稳定**。
- 对策：避免在 TS 中重写/调用 super 的 ReceiveTick；Tick 逻辑尽量放 C++（`BaseCharacter::Tick`）或蓝图中。

---

## 5. 给后续分析 AI 的排查流程建议

1. **先看是否崩溃**：检查 `Saved/Crashes/` 最新文件夹 → `CrashContext.runtime-xml` 的 `<ErrorMessage>`；再打开崩溃目录内日志，看 `Critical error` 前 30 行（崩溃时引擎正在做什么——地图加载/打开资产/编译着色器）。
2. **对照本清单**：崩溃栈全在 CoreUObject + 启动期 → 优先怀疑 **R1（蓝图 mixin 重入）** 或 BUG-03（SM6 shader）；`UAssetEditorSubsystem` → BUG-02 模式；编辑器能开但功能异常 → 查 R2~R9。
3. **看日志警告**：`Saved/Logs/PTGAS.log` 中 grep `Warning|Error`，注意区分环境噪音（BUG-09）与真实问题（bind 失败、VerifyImport、SpawnActor 失败、材质编译失败）。
4. **核对引擎版本**：确认 `PTGAS.uproject` 的 EngineAssociation=5.3 与所用引擎（`K:/Epic Games/UE_5.3`）一致；资产 empty engine version 警告的处理见 BUG-04。
5. **查 git**：`git log --oneline`，看最近提交是否涉及架构变更（mixin 目标、UFUNCTION 签名、资产路径），变更后是否重新保存了相关蓝图。
6. **TS 侧排查**：改动过 C++/蓝图后，确认 `tsc` 编译通过、`Content/JavaScript` 是最新产物；`MainGame.ts` import 顺序；`TypeScript/Blueprints` 下新文件是否已注册。
7. **修复后验证**：本项目的经验是"修完必须完整重启编辑器 + 打开 Main_Map + PIE 跑一遍技能/死亡/UI"，仅热重载无法暴露加载时序类崩溃。

---

## 6. 项目作者总结的实战问题与经验（#1~#17）

> 以下为项目作者开发过程中实际踩坑总结，经筛选**全部保留**（均有实用价值），并补充代码证据与状态标注。编号沿用作者原始编号，便于对照。

### 6.1 环境与工具链

| # | 问题 | 处理/经验 | 状态 |
|---|---|---|---|
| 1 | .NET 版本不对：UE 5.3 需搭配 .NET 6.0 | 项目根目录加 `global.json` 指定 SDK 版本 | ✅ 已配置：`{"sdk":{"version":"6.0.428","rollForward":"latestFeature"}}`（`PTGAS/global.json`） |
| 2 | NuGet 配置文件引用了已删除的 D 盘路径 | 找到 nuget.config（全局 `%AppData%\NuGet\NuGet.Config` 或项目级），删除残留路径行 | ⚠️ 项目目录内未找到 nuget.config，属本机全局配置；换机器/重装 VS 后还原失败先查此项 |
| 3 | VS 共享库/SDK 位置引用已删除的 D 盘，卸载重装无效 | 需改**注册表**（VS 共享组件/SDK 路径注册项） | ⚠️ 本机环境特有；重装无效时走注册表 |
| 4 | Rider 直接打开 .sln 卡死 | 退出 Rider → 删除 `.idea` 目录（项目里存在双份 `.idea.PTGAS` / `.idea.PTGAS.dir`）→ 改用 Rider 打开 `.uproject` | ✅ 经验有效 |

### 6.2 崩溃类问题（蓝图/mixin）

| # | 问题 | 处理/经验 | 关联 |
|---|---|---|---|
| 7 | 右键/左键点一个 GA 蓝图文件，编辑器直接崩溃 | 未找到根治方法 → **删除该蓝图，重建一个同名的重新设置** | 与 BUG-02（打开蓝图编辑器崩溃）同类现象；作者用删除重建绕过 |
| 9 | ts 文件写好后，编辑器启动游戏直接就退 | **蓝图的继承函数没连接**：蓝图必须连接/实现继承的（BlueprintNativeEvent 等）函数，否则启动即退 | 与 BUG-05（Failed to bind native function）同族；改 C++ 函数后蓝图节点要重新连接并保存 |
| 10 | 一个父类多个子类都有 mixin 时，**ts 中禁用 `super.xxx` 直接调用父类函数**（调用链重复执行 → 崩溃） | 10.1 原型链/蓝图节点 super 同理，父类 TS 未使用相关函数时尤其危险；10.2 场景中旧 Actor 实例的过期序列化数据；10.3 判定存在后把内容写在 `{}` 内；10.4 **Puerts 的 blueprint.mixin 对 ReceiveTick 这类高频 BlueprintImplementableEvent 支持不稳定**（代码证据：`BP_Enemy.ts:57-58` 注释"这段导致了崩溃"）；10.5 在 Base.ts 新建 `BaseInit()` 包装一层（代码已采用：`BP_BaseCharacter.BaseInit()`）；10.6 蓝图里没有的东西（调用到父函数）在 TS 中可能无法使用 | 代码证据：`BP_Player.ts:48`、`BP_Enemy.ts:25` 的 `super.ReceiveBeginPlay()` 均被注释；`super.InitAbility()/HPChangedEvent()` 保留使用（说明部分 super 可用，崩溃主要发生在事件/高频函数上） |
| 16 | 没打开编辑器就直接崩溃（BP_GameMode→BP_Player→BP_PlayerController 链路） | **真正原因**：这三个蓝图内部出现问题，打开蓝图或对应关卡即崩溃。解决：git 历史回溯，或删除重建。作者列出 11 个可能原因（见下） | 与 BUG-01/02 同族 |

**#16 的 11 个可能原因（作者排查清单，全部保留）：**

1. **`Main_Map.umap` 中放置了损坏的资产/蓝图**（PostLoad/BeginPlay/构造函数空指针；地图保存过程中进程被强关）。排查：检查地图中的 Actor。
2. **Puerts TS 脚本/生成代码未同步**（TS 没编译、生成代码丢失、C++ 绑定与 TS 不匹配 → 构造 CDO 时 CoreUObject 空指针崩溃）。**排查方法：在 MainGame.ts 中注释掉 import 逐条二分定位** ← 强烈推荐
3. **C++（尤其 GAS 相关）构造函数/PostInitProperties 中未判空的指针**（Asset/Subsystem 获取失败）。
4. **缓存损坏**：删 `Intermediate`、`Saved`、`DerivedDataCache`、`.vs`、`Binaries` → Generate Visual Studio project files → 打开 .sln 重新生成（缓存/旧构建记录损坏类问题）。
5. **Git LFS 丢文件**：用文本方式打开 .uasset，若内容是一行 `version https://git-lfs.github.com/spec/v1...` 指针文本 = **LFS 文件丢失**（正常 .uasset 打开是乱码）。← 资产"损坏"先查此项
6. **代码书写错误**（字母/单词/参数/库名）。
7. **Puerts 底层 bug**：ts 接管蓝图时导致蓝图无法打开 → 直接删除报错蓝图重新写。
8. **C++ 构造函数/蓝图构造脚本中使用 TS 代码逻辑**（序列化顺序问题）。
9. **运行过游戏或 TS 注入后直接保存蓝图 .uasset**，下次加载（尚未运行 TS 时）引用为空。
10. **蓝图创建的函数与 TS 所指向的函数不同**（Kismet 重编译无法解析"蓝图字节码 + Puerts Native 句柄"混合结构）→ 不要用蓝图创建的函数来重写 TS 函数。
11. **给蓝图资产做 mixin 必然物理崩溃**（处理成功：mixin→C++，蓝图继承）→ 即 BUG-01 根因。

### 6.3 TS/Puerts 开发经验

| # | 问题 | 处理/经验 |
|---|---|---|
| 5 | 编写的 ts 文件没生效 | MainGame.ts 底部没添加新文件的 import 路径（手动添加；或依赖 FileWatcher.ts 自动追加——注意其追加顺序问题，见 R7） |
| 6 | 导入路径规范 | 资产路径以 `/Game` 开头（如 `/Game/BluePrints/...`）；引擎/脚本类以 `UE` 开头（`import * as UE from "ue"`，如 `UE.Class.Load`）。蓝图类路径要带 `_C` 后缀（见 #14） |
| 8 | 新建 ts 文件路径爆红（无类型提示） | 编辑器新建内容后没点刷新按钮 → 类型声明里没有相关路径/对象提示。在编辑器（PuertsEditor）里刷新/重新生成类型即可 |
| 11 | **UI 控件的 ts 文件也必须 import 到 MainGame.ts**，否则无法执行逻辑 | 原因：TS 编译器看到 UMG_EnemyBar 只被当作类型使用（`as UMG_EnemyBar`）时视为"仅类型导入"，Puerts 模块加载阶段可能不触发该模块执行 → 嵌套 require 链路（BP_Enemy.ts → BP_BaseCharacter.ts）上的 mixin 不注册。**经验法则：Widget/UI 类必须在 MainGame.ts 显式 import，不要依赖间接引入**（代码已遵循：MainGame.ts:40） |
| 13 | TS 类变量 undefined（Die、ABP_Sinbi 在 ReceiveBeginPlay 前都是 undefined） | mixin 模式下实例由 UE 创建、非 JS new：构造函数不调用、字段初始化器不执行（详见 R12） |
| 14 | AI 行为树没启动 | 行为树任务文件（BTT_*）在 ts 中导入时没加 `_C` 后缀（AssetPath 里都是 `_C` 结尾，漏检查）。行为树任务蓝图路径必须带 `_C`（对应 BUG-07 的静默失败模式） |
| 15 | 出现未定义的报错 | ① 定义位置问题（ts/蓝图两侧都要有）；② begin 初始化时的调用顺序不对（见 R3） |

### 6.4 UI 制作经验

| # | 问题 | 处理/经验 |
|---|---|---|
| 17 | Bar 进度条：背景图与填充图颜色不一致 | 原因：控件"外观-颜色"不是纯白时，背景图不受外观影响，而填充图会叠加外观颜色（含父类传递）。解决：把外观颜色设为纯白 |

## 7. 附：崩溃时间线（Saved/Crashes）

| 时间 | 崩溃点 |
|---|---|
| 08-06 16:53 ~ 08-07 01:20 | AV 0x30（启动加载）x3 |
| 08-07 17:22 ~ 19:22 | AV 0x30 x10 |
| 08-07 21:29 / 22:59 | OpenEditorForAsset x2 |
| 08-09 18:03 | AV 0x30 |
| 08-09 18:14~18:21 | FinishCompilation / BlockOnShaderMapCompletion / OpenEditorForAsset x3（同一会话） |
| 08-09 19:14 ~ 23:51 | AV 0x30 x5、OpenEditorForAsset x1 |
| 08-10 00:29 | ✅ 提交 5584c20 修复 PlayerController mixin 崩溃 |
| 08-30（本轮） | ✅ GA_Dash 技能崩溃（AV writing 0x1）：mixin 覆盖带参 `K2_OnEndAbility(bool)` 导致（见 BUG-11） |

> 崩溃集中在"蓝图类 mixin"引入之后、修复提交之前；修复后无新崩溃记录（截至本文档编写时）。2026-08-30 新增 BUG-11（GA_Dash，已修复）。
