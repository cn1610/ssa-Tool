# 目录结构规范 (Directory Structure Guidelines)

## 📋 概述

本文档定义了项目目录结构的规范，帮助保持代码库的组织性和可维护性。良好的目录结构使项目更容易导航、理解和扩展。

---

## 🗂️ 通用目录布局

### 顶级结构

```
project-root/
├── .cursor/              # 📘 Cursor AI 配置和规范
├── .github/              # 🔧 GitHub 配置 (Actions, Templates)
├── .vscode/              # 🔧 VS Code 配置
├── config/               # ⚙️ 配置文件
├── docs/                 # 📚 项目文档
├── scripts/              # 🛠️ 构建和工具脚本
├── src/                  # 💻 源代码
├── tests/                # 🧪 测试文件
├── .cursorrules          # 📜 Cursor 核心规则
├── .env.example          # 🔐 环境变量模板
├── .gitignore            # 🚫 Git 忽略规则
├── README.md             # 📖 项目说明
├── CHANGELOG.md          # 📋 版本变更记录
└── package.json          # 📦 依赖管理（或对应语言的配置）
```

---

## 📁 各目录详细规范

### `.cursor/` - AI 配置目录

```
.cursor/
├── architecture.md       # 架构设计指南
├── coding-standards.md   # 编码规范
├── ai-collaboration.md   # AI 协作规范
├── directory-structure.md # 目录结构规范（本文件）
├── quality-assurance.md  # 质量保证规范
├── git-conventions.md    # Git 使用规范
└── project-context.md    # 项目特定上下文（可选）
```

### `src/` - 源代码目录

根据项目类型，可能有不同的组织方式：

#### 按功能组织 (Feature-based)

```
src/
├── features/
│   ├── auth/
│   │   ├── components/
│   │   ├── hooks/
│   │   ├── services/
│   │   ├── types/
│   │   └── index.ts
│   ├── users/
│   │   ├── components/
│   │   ├── hooks/
│   │   ├── services/
│   │   ├── types/
│   │   └── index.ts
│   └── orders/
│       └── ...
├── shared/
│   ├── components/
│   ├── hooks/
│   ├── utils/
│   └── types/
└── index.ts
```

#### 按层级组织 (Layer-based)

```
src/
├── controllers/          # 请求处理
├── services/             # 业务逻辑
├── repositories/         # 数据访问
├── models/               # 数据模型
├── middleware/           # 中间件
├── utils/                # 工具函数
├── types/                # 类型定义
├── config/               # 配置加载
└── index.ts              # 入口文件
```

#### 前端项目组织

```
src/
├── assets/               # 静态资源
│   ├── images/
│   ├── fonts/
│   └── styles/
├── components/           # 可复用组件
│   ├── ui/               # 基础 UI 组件
│   └── business/         # 业务组件
├── pages/                # 页面组件
├── layouts/              # 布局组件
├── hooks/                # 自定义 Hooks
├── services/             # API 服务
├── store/                # 状态管理
├── utils/                # 工具函数
├── types/                # 类型定义
├── constants/            # 常量定义
└── App.tsx               # 根组件
```

### `tests/` - 测试目录

```
tests/
├── unit/                 # 单元测试
│   ├── services/
│   └── utils/
├── integration/          # 集成测试
│   └── api/
├── e2e/                  # 端到端测试
│   └── flows/
├── fixtures/             # 测试数据
├── mocks/                # Mock 对象
└── helpers/              # 测试辅助函数
```

### `docs/` - 文档目录

```
docs/
├── api/                  # API 文档
├── guides/               # 使用指南
├── architecture/         # 架构文档
│   └── decisions/        # 架构决策记录 (ADR)
└── assets/               # 文档资源（图片等）
```

### `scripts/` - 脚本目录

```
scripts/
├── build/                # 构建脚本
├── deploy/               # 部署脚本
├── db/                   # 数据库脚本
│   ├── migrations/
│   └── seeds/
└── tools/                # 工具脚本
```

### `config/` - 配置目录

```
config/
├── default.ts            # 默认配置
├── development.ts        # 开发环境
├── production.ts         # 生产环境
├── test.ts               # 测试环境
└── index.ts              # 配置加载器
```

---

## 📛 命名规范

### 目录命名

```
✅ 推荐：
- 使用 kebab-case（小写字母，连字符分隔）
- 名称简洁且描述性强
- 使用复数形式表示集合

示例：
user-management/
api-handlers/
shared-components/

❌ 避免：
- camelCase 或 PascalCase
- 下划线分隔
- 缩写（除非广为人知）
- 过长的名称
```

### 文件命名

| 类型 | 命名风格 | 示例 |
|------|----------|------|
| 组件文件 | PascalCase | `UserProfile.tsx` |
| 工具/服务 | kebab-case | `user-service.ts` |
| 常量文件 | kebab-case | `api-constants.ts` |
| 类型定义 | kebab-case | `user-types.ts` |
| 测试文件 | 源文件 + .test/.spec | `user-service.test.ts` |
| 样式文件 | 组件同名 | `UserProfile.css` |

---

## 📏 目录深度规范

### 最大深度建议

```
推荐：不超过 4 层
最大：不超过 6 层

示例（4层）：
src/features/users/components/UserCard.tsx
└─1─┴───2───┴──3──┴────4────┴─── 文件

过深时的信号：
- 导入路径过长
- 难以定位文件
- 相关文件分散
```

### 解决过深嵌套

```
1. 使用路径别名：
   @/features/users 替代 ../../features/users

2. 扁平化结构：
   合并相关的小目录

3. 重新组织：
   按功能而非技术类型组织
```

---

## 🔗 模块边界

### Index 文件 (Barrel Exports)

```typescript
// features/users/index.ts
// 公开 API，隐藏内部实现

// ✅ 公开
export { UserService } from './services/user-service';
export { UserProfile } from './components/UserProfile';
export type { User, UserRole } from './types';

// ❌ 不公开（内部实现）
// validateUser, formatUserName 等辅助函数
```

### 模块依赖规则

```
推荐的依赖方向：

pages → features → shared
            ↓
        services → repositories
            ↓
          models

❌ 避免循环依赖：
A → B → C → A  ← 禁止！
```

---

## 📦 特殊文件位置

### 配置文件

```
项目根目录：
├── .cursorrules          # Cursor 规则
├── .eslintrc.js          # ESLint 配置
├── .prettierrc           # Prettier 配置
├── tsconfig.json         # TypeScript 配置
├── jest.config.js        # Jest 配置
├── package.json          # 包管理
└── docker-compose.yml    # Docker 配置
```

### 环境变量

```
├── .env                  # 本地环境变量（不提交）
├── .env.example          # 环境变量模板（提交）
├── .env.development      # 开发环境
├── .env.production       # 生产环境（不提交）
└── .env.test             # 测试环境
```

---

## 🎯 项目类型模板

### Node.js/Express API

```
project/
├── src/
│   ├── controllers/
│   ├── services/
│   ├── repositories/
│   ├── models/
│   ├── middleware/
│   ├── routes/
│   ├── utils/
│   ├── types/
│   ├── config/
│   └── app.ts
├── tests/
├── scripts/
├── docs/
└── ...
```

### React 应用

```
project/
├── public/
├── src/
│   ├── assets/
│   ├── components/
│   ├── pages/
│   ├── hooks/
│   ├── services/
│   ├── store/
│   ├── utils/
│   ├── types/
│   ├── styles/
│   ├── App.tsx
│   └── index.tsx
├── tests/
└── ...
```

### Python 项目

```
project/
├── src/
│   └── package_name/
│       ├── __init__.py
│       ├── core/
│       ├── api/
│       ├── services/
│       ├── models/
│       └── utils/
├── tests/
├── docs/
├── scripts/
├── requirements.txt
└── setup.py
```

### 全栈项目

```
project/
├── client/               # 前端
│   ├── src/
│   └── ...
├── server/               # 后端
│   ├── src/
│   └── ...
├── shared/               # 共享代码
│   └── types/
├── scripts/
├── docs/
└── docker-compose.yml
```

---

## 📝 AI 助手指南

### 创建新文件时

1. **确认位置**: 根据文件类型选择正确目录
2. **遵循命名**: 使用项目的命名约定
3. **更新导出**: 如需要，更新 index.ts
4. **保持一致**: 与同类文件结构一致

### 重组目录时

1. **理解现状**: 先了解当前结构
2. **小步变更**: 一次移动少量文件
3. **更新引用**: 修复所有导入路径
4. **验证功能**: 确保重组后功能正常

### 禁止行为

```
❌ 不要：
- 创建与现有结构冲突的新目录
- 在错误位置创建文件
- 忽视项目的组织约定
- 创建过深的嵌套结构
```

---

*最后更新: 2026-01-14*
