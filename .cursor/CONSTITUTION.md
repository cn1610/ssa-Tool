# 软件项目开发宪法 (Project Constitution)

**地位**: 项目的"灵魂"与强制法典  
**版本**: 2.0.0  
**更新日期**: 2026-01-14

> "让地图与地形保持一致，否则地形将会迷失。"  
> "Keep the map aligned with the terrain, or the terrain will be lost."

---

## 📋 快速导航

| 章节 | 内容 | 适用场景 |
|------|------|---------|
| [1. 核心同步协议](#1-核心同步协议) | 文档与代码同步规则 | 所有开发活动 |
| [2. 文档层级体系](#2-文档层级体系) | 四级文档架构 | 文档管理 |
| [3. 代码规范协议](#3-代码规范协议) | Header 和 .folder.md | 代码编写 |
| [4. 项目架构标准](#4-项目架构标准) | 分层架构约束 | 架构设计 |
| [5. AI 协作规则](#5-ai-协作规则) | AI 行为准则 | AI 协作 |
| [6. 版本控制规范](#6-版本控制规范) | Git 提交规范 | 代码提交 |
| [7. 项目特定配置](#7-项目特定配置) | 可填充模板 | 项目初始化 |
| [8. 质量保证](#8-质量保证) | 测试和审查 | 质量控制 |

---

## 1. 核心同步协议 (Mandatory)

### 1.1 原子更新规则 (Atomic Update Rule)

**任何功能、架构、写法更新，必须在代码修改完成后，[立即] 同步更新对应目录的子文档。**

```
代码变更 → 更新文件 Header 注释
文件变更 → 更新所属文件夹的 .folder.md
架构变更 → 更新 docs/ 相关文档
全局影响 → 更新根目录 README.md
```

### 1.2 递归触发机制 (Recursive Trigger)

```mermaid
graph TD
    A[文件变更] --> B[更新文件 Header]
    B --> C[更新所属 .folder.md]
    C --> D{是否影响全局?}
    D -->|是| E[更新 docs/ 文档]
    D -->|否| F[验证一致性]
    E --> F
    F --> G{是否影响部署?}
    G -->|是| H[更新部署文档]
    G -->|否| I[完成]
    H --> I
```

### 1.3 分形自洽原则 (Fractal Self-Consistency)

**确保系统在任何一个子目录下，AI 都能通过该目录的文档重建局部世界观。**

- 每个模块目录应包含 `.folder.md` 说明其职责
- 每个关键文件应包含 Header 注释说明其输入/输出/位置
- 文档应保持极简（3-5 行核心原则）

---

## 2. 文档层级体系

### 2.1 四级文档架构

```
┌─────────────────────────────────────────────────────────────┐
│ Level 1: 根目录 README.md                                    │
│          (项目概览、快速开始、核心信息)                        │
├─────────────────────────────────────────────────────────────┤
│ Level 2: docs/ 目录                                          │
│          (详细设计文档、架构图、API 文档)                      │
├─────────────────────────────────────────────────────────────┤
│ Level 3: 各模块 .folder.md                                   │
│          (模块级说明、职责边界、局部约束)                      │
├─────────────────────────────────────────────────────────────┤
│ Level 4: 文件 Header 注释                                    │
│          (函数/类说明、输入输出、位置作用)                     │
└─────────────────────────────────────────────────────────────┘
```

### 2.2 文档更新触发器

| 变更类型 | 必须更新的文档 | 示例 |
|---------|--------------|------|
| 代码逻辑变更 | Level 4 (文件 Header) | 修改函数逻辑 |
| 文件增删改名 | Level 3 (`.folder.md`) | 新增服务文件 |
| 架构调整 | Level 2 (`docs/`) | 新增模块、改变依赖 |
| 全局变更 | Level 1 (`README.md`) | 项目名称、核心功能变更 |

### 2.3 docs/ 推荐结构

```
docs/
├── 01_product/           # 产品需求
│   ├── requirements.md
│   └── user-stories.md
├── 02_architecture/      # 架构设计
│   ├── overview.md
│   ├── decisions/        # 架构决策记录 (ADR)
│   └── diagrams/
├── 03_database/          # 数据库设计
│   ├── schema.md
│   └── migrations.md
├── 04_api/               # API 设计
│   ├── endpoints.md
│   └── contracts.md
└── 05_deployment/        # 部署文档
    ├── setup.md
    └── environments.md
```

---

## 3. 代码规范协议

### 3.1 文件 Header 注释协议 (In/Out/Pos Protocol)

每个关键文件应在文件头部包含以下信息：

**Python 示例**:
```python
"""
[INPUT]: (参数类型) - 输入说明
[OUTPUT]: (返回类型) - 输出说明
[POS]: 在系统中的位置和作用
[DEPS]: 主要依赖模块
[PROTOCOL]:
  1. 一旦本文件逻辑变更，必须同步更新此 Header
  2. 更新后必须上浮检查所属文件夹的 .folder.md 是否依然准确
"""
```

**TypeScript/JavaScript 示例**:
```typescript
/**
 * [INPUT]: (参数类型) - 输入说明
 * [OUTPUT]: (返回类型) - 输出说明
 * [POS]: 在系统中的位置和作用
 * [DEPS]: 主要依赖模块
 * [PROTOCOL]:
 *   1. 一旦本文件逻辑变更，必须同步更新此 Header
 *   2. 更新后必须上浮检查所属文件夹的 .folder.md
 */
```

### 3.2 文件夹文档协议 (.folder.md)

每个重要文件夹应包含 `.folder.md` 文件，遵循**三行极简原则**：

```markdown
# Folder: /path/to/folder

1. **地位 (Position)**: 在系统中的角色和职责
2. **逻辑 (Logic)**: 核心工作流程和数据流向
3. **约束 (Constraints)**: 必须遵守的规则和限制
```

**示例**:
```markdown
# Folder: /src/services

1. **地位**: 业务逻辑层，负责处理核心业务规则，是控制器和数据层之间的桥梁。
2. **逻辑**: 接收控制器请求 → 调用数据模型 → 执行业务规则 → 返回处理结果。
3. **约束**: 
   - 禁止直接处理 HTTP 请求/响应
   - 必须使用依赖注入获取数据库连接
   - 所有方法必须包含错误处理和日志记录
```

### 3.3 命名约定

| 类型 | 风格 | 示例 |
|------|------|------|
| 文件名 | kebab-case | `user-service.ts` |
| 目录名 | kebab-case | `user-management/` |
| 类名 | PascalCase | `UserService` |
| 函数/方法 | camelCase | `getUserById` |
| 常量 | SCREAMING_SNAKE_CASE | `MAX_RETRY_COUNT` |
| 私有成员 | 前缀下划线 | `_privateMethod` |
| 布尔变量 | is/has/can 前缀 | `isActive`, `hasPermission` |

### 3.4 代码组织原则

```
单一职责: 每个文件只有一个主要职责
导入分组: 标准库 → 第三方库 → 本地模块
函数长度: 推荐 ≤20 行，最大 ≤50 行
参数数量: 推荐 ≤3 个，超过使用对象参数
文件长度: 推荐 ≤300 行，最大 ≤500 行
```

---

## 4. 项目架构标准

### 4.1 推荐目录结构

```
project-root/
├── .cursor/              # Cursor AI 规范文档
│   ├── CONSTITUTION.md   # 本文件
│   ├── architecture.md
│   ├── coding-standards.md
│   └── ...
├── src/                  # 源代码
│   ├── api/              # API 层 (路由/控制器)
│   ├── services/         # 业务逻辑层
│   ├── models/           # 数据模型层
│   ├── repositories/     # 数据访问层
│   ├── utils/            # 工具函数
│   └── config/           # 配置文件
├── docs/                 # 项目文档
├── tests/                # 测试文件
├── scripts/              # 运维脚本
├── .cursorrules          # Cursor 规则文件 (引用本宪法)
└── README.md             # 项目概览
```

### 4.2 分层架构约束

```
┌─────────────────────────────────────┐
│      表现层 (Presentation)          │
│      (Controllers, Routes)          │
├─────────────────────────────────────┤
│             ↓ 只能调用              │
├─────────────────────────────────────┤
│      业务逻辑层 (Business Logic)    │
│      (Services)                     │
├─────────────────────────────────────┤
│             ↓ 只能调用              │
├─────────────────────────────────────┤
│      数据访问层 (Data Access)       │
│      (Repositories, Models)         │
├─────────────────────────────────────┤
│             ↓ 只能调用              │
├─────────────────────────────────────┤
│      外部服务 (External)            │
│      (Database, APIs, Cache)        │
└─────────────────────────────────────┘
```

### 4.3 架构禁止行为

❌ **绝对禁止**:
- 表现层直接访问数据库
- 数据访问层包含业务逻辑
- 跨层级调用（除非明确声明为工具函数）
- 循环依赖

---

## 5. AI 协作规则

### 5.1 工作流程

```mermaid
graph TD
    A[接收任务] --> B[阅读相关 .folder.md]
    B --> C[阅读文件 Header]
    C --> D[理解局部上下文]
    D --> E[执行代码修改]
    E --> F[更新文件 Header]
    F --> G[更新 .folder.md]
    G --> H{是否影响全局?}
    H -->|是| I[更新 docs/]
    H -->|否| J[验证一致性]
    I --> J
    J --> K[完成]
```

### 5.2 强制行为

**你是这个分形系统的守护者。任何时候你感到逻辑模糊，请先通过更新各级文档来校准你的认知。**

✅ **必须做**:
- 修改前先阅读相关文档和 `.folder.md`
- 遵循现有的代码风格和架构模式
- 使用类型提示/类型注解
- 添加适当的错误处理和日志
- 考虑性能和可维护性
- **代码与文档同步更新**

❌ **禁止做**:
- 跳过文档更新直接提交代码
- 违反分层架构原则
- 在不适当的层级编写业务逻辑
- 修改数据模型后不生成迁移文件
- 添加新功能不更新相关文档
- 硬编码敏感信息

### 5.3 沟通规范

- **语言**: 使用中文回复（代码注释使用英文）
- **简洁**: 避免冗长解释，直击要点
- **可视化**: 使用 Mermaid 图表解释复杂逻辑
- **引用**: 提及具体文件时使用相对路径

---

## 6. 版本控制规范

### 6.1 Git 提交规范

```
<type>(<scope>): <subject>

<body>

<footer>
```

**Type 类型**:
| Type | 描述 | 示例 |
|------|------|------|
| `feat` | 新功能 | feat(auth): 添加 JWT 认证 |
| `fix` | Bug 修复 | fix(cart): 修复总价计算 |
| `docs` | 文档更新 | docs(readme): 更新安装步骤 |
| `style` | 代码格式 | style: 修复缩进 |
| `refactor` | 重构 | refactor(user): 简化验证逻辑 |
| `perf` | 性能优化 | perf(query): 添加数据库索引 |
| `test` | 测试相关 | test(auth): 添加登录测试 |
| `chore` | 构建/工具 | chore(deps): 更新依赖 |

### 6.2 分支策略

```
main (生产)
  ↑
develop (开发)
  ↑
feature/* (功能分支)
bugfix/* (Bug 修复)
hotfix/* (紧急修复)
release/* (发布准备)
```

---

## 7. 项目特定配置

> ⚠️ **重要**: 以下部分必须根据具体项目填写

### 7.1 项目基本信息

```yaml
项目名称: [填写项目名称]
项目类型: [Web应用/移动应用/桌面应用/库/工具/其他]
主要语言: [Python/TypeScript/JavaScript/Java/Go/其他]
AI 沟通语言: 中文
```

### 7.2 技术栈配置

**前端** (如适用):
```yaml
框架: [React/Vue/Angular/Next.js/其他]
样式方案: [Tailwind/CSS Modules/Styled Components/其他]
状态管理: [Redux/Zustand/Context API/其他]
构建工具: [Vite/Webpack/其他]

特定约束:
  - [例: 禁止在组件中直接调用 API，使用 services/ 层]
  - [例: 必须使用 TypeScript 严格模式]
```

**后端** (如适用):
```yaml
框架: [FastAPI/Express/Django/Spring Boot/其他]
数据库: [PostgreSQL/MySQL/MongoDB/其他]
ORM: [SQLAlchemy/Prisma/TypeORM/其他]
缓存: [Redis/Memcached/其他]

特定约束:
  - [例: 业务逻辑必须在 services/ 层]
  - [例: 必须使用异步数据库操作]
```

### 7.3 业务领域约束

```yaml
核心实体:
  - [填写，例: User (用户)]
  - [填写，例: Order (订单)]

权限模型:
  角色体系: [例: ADMIN, USER, GUEST]
  权限检查: [例: 装饰器/@require_role/中间件]

关键约束:
  - [填写，例: 用户认证统一通过 auth.py]
  - [填写，例: 所有数据必须支持组织隔离]
```

### 7.4 数据库迁移规范

```yaml
迁移工具: [Alembic/Prisma Migrate/TypeORM/其他]

迁移流程:
  1. [例: 修改 models.py]
  2. [例: alembic revision --autogenerate -m "描述"]
  3. [例: 检查生成的迁移文件]
  4. [例: alembic upgrade head]

约束:
  - [例: 生产环境迁移前必须备份数据库]
  - [例: 禁止手动编辑迁移文件]
```

### 7.5 常用命令

```bash
# 启动开发服务器
[填写，例: npm run dev]

# 运行测试
[填写，例: pytest]

# 数据库迁移
[填写，例: alembic upgrade head]

# 代码格式化
[填写，例: black . && prettier --write .]

# 类型检查
[填写，例: mypy . / tsc --noEmit]
```

---

## 8. 质量保证

### 8.1 测试要求

```yaml
单元测试:
  工具: [pytest/Jest/JUnit/其他]
  覆盖率: [例: 核心业务逻辑 >80%]

集成测试:
  工具: [pytest-asyncio/Supertest/其他]

端到端测试:
  工具: [Playwright/Cypress/Selenium/其他]

约束:
  - 关键功能必须有测试覆盖
  - PR 合并前必须通过所有测试
  - Bug 修复必须有回归测试
```

### 8.2 代码审查清单

- [ ] 代码是否符合项目编码规范？
- [ ] 是否有适当的错误处理？
- [ ] 是否有必要的测试覆盖？
- [ ] 是否有安全漏洞？
- [ ] 性能是否可接受？
- [ ] 文档是否已同步更新？

### 8.3 文档维护检查清单

在完成任何代码修改后，使用此清单验证文档同步：

- [ ] 文件 Header 注释已更新 (Level 4)
- [ ] 所属文件夹 `.folder.md` 已检查 (Level 3)
- [ ] (如适用) `docs/` 相关文档已更新 (Level 2)
- [ ] (如适用) 根目录 `README.md` 已更新 (Level 1)
- [ ] Git 提交信息遵循规范
- [ ] 相关测试已通过

---

## 9. 宪法修订流程

本宪法本身也需要维护：

1. **提出修订**: 在团队会议或 Issue 中讨论
2. **更新版本号**: 遵循语义化版本 (MAJOR.MINOR.PATCH)
3. **记录变更**: 在下方"变更历史"中记录
4. **通知团队**: 确保所有成员知晓变更

### 变更历史

| 版本 | 日期 | 变更内容 | 修订人 |
|------|------|---------|--------|
| 2.0.0 | 2026-01-14 | 整合分形文档系统，添加四级文档体系 | AI |
| 1.0.0 | 2026-01-14 | 初始版本 | AI |

---

## 附录 A: 快速参考

### 生成 .folder.md 模板

```bash
echo "# Folder: $(pwd)

1. **地位 (Position)**: [在系统中的角色]
2. **逻辑 (Logic)**: [核心工作流程]
3. **约束 (Constraints)**: [必须遵守的规则]
" > .folder.md
```

### 检查缺少 .folder.md 的目录

```bash
find src -type d -not -path "*/node_modules/*" \
  -exec sh -c '[ ! -f "$1/.folder.md" ] && echo "Missing: $1"' _ {} \;
```

### 文件 Header 模板

```python
# Python
"""
[INPUT]: 
[OUTPUT]: 
[POS]: 
[DEPS]: 
[PROTOCOL]: 一旦变更，必须同步更新此 Header
"""
```

```typescript
// TypeScript
/**
 * [INPUT]: 
 * [OUTPUT]: 
 * [POS]: 
 * [DEPS]: 
 * [PROTOCOL]: 一旦变更，必须同步更新此 Header
 */
```

---

## 附录 B: 规范文档索引

| 文档 | 路径 | 内容 |
|------|------|------|
| 核心规则 | `.cursorrules` | Cursor 读取的精简规则 |
| 完整宪法 | `.cursor/CONSTITUTION.md` | 本文件 |
| 架构规范 | `.cursor/architecture.md` | 架构设计指南 |
| 编码规范 | `.cursor/coding-standards.md` | 编码风格指南 |
| AI 协作 | `.cursor/ai-collaboration.md` | AI 行为准则 |
| 目录结构 | `.cursor/directory-structure.md` | 目录组织规范 |
| 质量保证 | `.cursor/quality-assurance.md` | 测试和审查规范 |
| Git 规范 | `.cursor/git-conventions.md` | 版本控制规范 |

---

**维护者**: [填写团队名称]  
**设计理念**: 分形文档系统 (Fractal Documentation System)  
**核心哲学**: 代码会说谎，但架构不会。文档是架构的镜子。

---

*"让每个目录都能讲述自己的故事。"*
