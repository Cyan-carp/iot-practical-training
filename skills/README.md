# 本工作区选用的工程技能

本目录从 `PowerSystem/skills` 筛选出与文档治理、交付验收、开发环境隔离和公开仓库准备相关的技能，作为 `2026.12物联网实训` 工作区的默认工程方法。本工作区**仅使用单 Agent 工作流**，多 Agent 协作技能 `coordinate-agent-delivery` 已按所有者要求移除；其他分类（发布与运行、数据与模型、产品与智能体）在出现对应任务时再按需引入。

## 工程协作

| 用途 | 技能 |
| --- | --- |
| 建立或整理文档库、设计事实源、配置文档自动检查 | [maintain-engineering-docs](工程协作/maintain-engineering-docs/SKILL.md) |
| 设计并执行验收、判断完成条件、审计证据 | [verify-engineering-deliverables](工程协作/verify-engineering-deliverables/SKILL.md) |
| 区分本地开发、远程开发依赖和生产环境 | [separate-development-environments](工程协作/separate-development-environments/SKILL.md) |
| 从内部仓库整理公开源码与历史 | [prepare-public-repository](工程协作/prepare-public-repository/SKILL.md) |

## 已落地到本工作区的配置

- 文档治理配置：[tools/docs-governance.json](../tools/docs-governance.json)
- 文档检查器：[tools/check_docs.py](../tools/check_docs.py)（来源 `maintain-engineering-docs/scripts/check_docs.py`）
- 正式文档入口：[notes/00-项目笔记总入口.md](../notes/00-项目笔记总入口.md)
- 记忆与工作流程入口：[memory/README.md](../memory/README.md) 与 [AGENTS.md](../AGENTS.md)

## 使用约定

- 任务开始时先按 [AGENTS.md](../AGENTS.md) 的顺序接手，再按任务选用技能。
- `skills/` 视为参考来源，不在任务中直接改写技能定义；需要更新时从源目录重新筛选复制，并在对话记忆中记录。
- 同一套技能已复制注册到 [.codebuddy/skills](../.codebuddy/skills) 供 IDE 自动发现；更新 `skills/工程协作/` 后需同步复制到 `.codebuddy/skills/`。
