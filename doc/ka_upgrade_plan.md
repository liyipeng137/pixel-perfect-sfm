# PixSfM KA 升级改造计划（面向 COLMAP 3.13 + pyceres 2.6）

## 进展概要
- 2026-02-26
  - Phase 1（代码改造）: 已完成
    - CMake 切换为新依赖链：`Ceres::ceres` + `colmap::colmap`。
    - `_pixsfm` 构建裁剪为 KA 所需子模块（base/util/features/keypoint_adjustment）。
  - Phase 2（代码改造）: 已完成
    - `pyceres` 日志接口切换到 `pyceres.logging.minloglevel`。
    - 包入口移除对 BA/localization 的强导入。
  - Phase 3（代码改造）: 进行中
    - `refine_colmap` 已支持 BA 可选加载，KA-only 不再因 BA 模块阻塞。
    - `refine_hloc.PixSfM.refine_keypoints` 现有参数顺序保持不变。
  - 待用户验证
    - 使用本地 COLMAP 3.13 / pyceres 2.6 编译并运行 KA smoke case。
  - 2026-02-27（构建问题跟进）
    - 已根据用户构建日志修复 COLMAP 3.13 头文件路径变更：
      - `colmap/util/math.h` -> `colmap/math/math.h`
    - 已根据用户构建日志修复 Python 3.12 + pybind11 兼容问题路径：
      - third-party 构建改为 `find_package(pybind11 CONFIG REQUIRED)`，不再使用仓库内旧版 pybind11 子模块。
      - `setup.py` 自动注入 `-Dpybind11_DIR=$(python -c 'import pybind11; print(pybind11.get_cmake_dir())')`。
      - 移除对 `pybind11::module/embed` 的显式链接，改由 `pybind11_add_module` 处理模块链接。
    - 已根据最新日志修复 pybind11 target 作用域问题：
      - 将 `find_package(pybind11 CONFIG REQUIRED)` 从 `third-party/CMakeLists.txt` 提升到顶层 `CMakeLists.txt`。
      - 原因：在子目录查找会导致 `pybind11::module/lto` 对兄弟目录 `pixsfm` 不可见，触发 `pybind11Tools.cmake` 报错。
    - 已根据最新日志修复 `pybind11/embed.h` 缺失问题：
      - 在顶层 `CMakeLists.txt` 为全局编译显式注入 `pybind11_INCLUDE_DIRS`（或 `pybind11_INCLUDE_DIR`）；
      - 原因：`_pixsfm/src/helpers.h` 被 `pixsfm` 静态库多个头文件间接包含，不能只依赖 `_pixsfm` 模块 target 的 include 传递。
    - 已根据最新日志修复一批编译阻断问题：
      - `features/src/featuremap.cc`：修复 `THROW_CHECK(!p2D_idx_to_h5id_.empty())` 语句缺失分号导致的语法错误。
      - `features/src/featureview.cc`：适配 COLMAP 3.13 `Point3D` 接口，将 `.Track()` 访问改为 `.track` 字段访问。
    - 已根据最新日志修复 pybind11 3.0 绑定接口兼容问题：
      - `keypoint_adjustment/bindings.cc`：移除 `def_readwrite("loss", ...)` 上的 `py::keep_alive<1, 2>()`（pybind11 3.0 对 `def_property/def_readwrite` 不再支持 keep_alive）。
    - 下一步继续按用户新日志滚动修复其余接口差异。

## 目标
- 让 `pixsfm` 在新版依赖下可用，聚焦 **KA-only** 场景。
- 重点保证以下调用可运行（参数顺序按当前实现，不做变更）：
```python
from pixsfm.refine_hloc import PixSfM
refiner = PixSfM()
keypoints, _, _ = refiner.refine_keypoints(
    path_to_output_keypoints.h5,
    path_to_input_keypoints.h5,
    path_to_list_of_image_pairs,
    path_to_matches.h5,
    path_to_image_dir,
)
```

## 非目标
- 不保证 BA / localization / 全流程 SfM 可用。
- 不要求完全移除 COLMAP/Ceres，仅要求升级到新版本并维持 KA。
- 不考虑兼容旧版 colmap/pycolmap/pyceres。

## 版本边界（固定）
- COLMAP: 3.13.x（含其 python bindings / pycolmap）
- Ceres: 2.2.0
- pyceres: 2.6

## 现状与关键差异
- 现代码构建系统基于旧版 COLMAP 变量风格（`COLMAP_INCLUDE_DIRS/COLMAP_LIBRARIES`），新版 COLMAP 推荐 target 方式（`colmap::colmap`）。
- `pixsfm.__init__` 使用 `pyceres.glog.minloglevel`，而 pyceres 2.6 暴露的是 `pyceres.logging.minloglevel`。
- `_pixsfm` 初始化时硬依赖 `pycolmap` 和 `pyceres` 导入；对 KA 来说 `pycolmap` 主要是模块耦合，不是算法核心。
- 用户补充：调用参数顺序以当前代码实现为准，示例仅参考。

## 改造策略
- 采用“两层兼容”：
  - **构建层兼容**：优先适配新版 COLMAP/Ceres/pyceres，保留最小必要旧接口 shim。
  - **运行层兼容**：KA 路径尽量避免触发 BA/localization 的导入和初始化副作用。
- 采用“KA 优先切片”：
  - 优先让 `refine_hloc.PixSfM.refine_keypoints` 可用；
  - BA/localization 先降级为“可导入但不可用/显式报错”。

## 分阶段计划

### Phase 0：建立升级基线（0.5 天）
- 锁定依赖版本为本计划的固定版本边界。
- 约定：依赖构建与安装由用户执行，改造侧只负责代码适配。

### Phase 1：构建系统升级（1-2 天）
- 修改顶层 `CMakeLists.txt` 与 `pixsfm/CMakeLists.txt`：
  - 兼容 `colmap::colmap` target link。
  - 去除旧 `COLMAP_*` 变量依赖，不做旧版 fallback。
  - 明确 C++ 标准、Ceres 版本分支（2.x）与编译宏。
- 验收：
  - `_pixsfm` 能在新环境完成编译链接。
  - 编译配置明确依赖 `colmap::colmap` 与 Ceres 2.2.0。

### Phase 2：Python 绑定兼容层（1 天）
- `pyceres` 日志接口升级：
  - 直接切换到 `pyceres.logging.minloglevel`。
- `_pixsfm` 模块初始化：
  - 保持 `pyceres` 强依赖；
  - `pycolmap` 导入改为延迟/可控（KA-only 场景不应因 pycolmap 细节失败）。
- 验收：
  - `import pixsfm` 在新 pyceres 下成功。
  - 无 BA/localization 依赖时，KA 子模块仍可导入。

### Phase 3：KA-only 调用链打通（1-2 天）
- 梳理并收敛最小调用链：
  - `refine_hloc.PixSfM.refine_keypoints`
  - `extract.features_from_graph`
  - `keypoint_adjustment.*`
- 入口参数策略：
  - 保持当前 `refine_keypoints` 参数顺序。
  - 增加清晰的参数文档与错误提示，避免误用。
- 验收：
  - 按当前函数签名调用，可产出 `output_keypoints.h5`。

### Phase 4：隔离非 KA 模块（0.5-1 天）
- 对 BA/localization 相关路径做“软隔离”：
  - 延迟 import；
  - 或在 KA-only 模式下直接短路并给出清晰错误信息。
- 目的：避免非目标模块阻塞 KA 使用。
- 验收：
  - 即使 BA/localization 不可用，也不影响 KA 运行。

### Phase 5：回归测试与文档（1 天）
- 更新文档：
  - `README` 增加 KA-only 新版依赖安装方式；
  - 标注 BA/localization 暂不承诺。
- 验收：
  - 文档可复现环境和命令。
  - 功能验证由用户执行并反馈。

## 风险与对策
- COLMAP 3.13 C++ API 细节变更：
  - 对策：先修 CMake/链接，再逐个编译错误修接口。
- pycolmap 二进制与本地 COLMAP ABI 不一致：
  - 对策：优先使用同一源码树构建的 pycolmap。（补充：我将使用我提供的colmap-3.13.0版本的colmap和对应的python绑定）
- KA 模块间接触发 BA/localization 代码路径：
  - 对策：模块级延迟导入 + 明确 KA-only 运行开关。
- 调用参数顺序历史包袱：
  - 对策：保持当前签名不变，补强参数说明与报错信息。

## 里程碑定义（建议）
- M1：新环境下 `_pixsfm` 编译通过。
- M2：`import pixsfm` + `import pixsfm.keypoint_adjustment` 可用。
- M3：`PixSfM().refine_keypoints(...)` 在样例跑通。
- M4：提交 KA-only 使用文档；用户完成最终验证。

## 建议的首个落地 PR 切分
- PR1：CMake 升级到新依赖链（`colmap::colmap` + Ceres 2.2.0）与 `pyceres.logging` 适配。
- PR2：KA-only 导入链瘦身 + `refine_keypoints` 参数文档/报错改进。
- PR3：README 与 KA-only 运行说明更新，交付用户验证版本。

## 交付标准（Done Definition）
- 在目标环境中，用户仅按 KA 示例调用即可成功输出 refined keypoints。
- 失败时日志能明确指出依赖或参数问题，不出现静默失败。
- 文档提供可复现安装与运行步骤。
