# 用户及权限管理 — 数据库表设计

> 数据库表设计

## 身份表

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | INT | PK | NOT NULL | — |
| 身份ID | VARCHAR(64) | UK | NOT NULL | — |
| 身份类型 | TINYINT | UK | NOT NULL | 0-未知<br>1-C端用户<br>2-B端用户 |
| 身份备注 | VARCHAR(64) | — | NOT NULL | — |

## 角色表

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | INT | PK | NOT NULL | — |
| 角色ID | VARCHAR(64) | UK | NOT NULL | — |
| 角色类型 | TINYINT | UK | NOT NULL | 0-未知<br>1-超级管理员<br>2-普通管理员<br>3-普通用户<br>4-临时用户 |
| 角色备注 | VARCHAR(64) | — | NOT NULL | — |

## 操作表

描述系统中包含有哪些操作。

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | INT | PK | NOT NULL | — |
| 操作ID | VARCHAR(64) | UK | NOT NULL | — |
| 操作 | VARCHAR(255) | NK | NOT NULL | URL |
| 操作备注 | VARCHAR(64) | — | NOT NULL | — |

## 用户表

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | NOT NULL | — |
| 用户ID | VARCHAR(64) | UK | NOT NULL | — |
| 绑定手机号 | VARCHAR(32) | UK | NULL | — |
| 邮箱 | VARCHAR(32) | UK | NULL | — |
| 用户昵称 | VARCHAR(64) | UK | NULL | 用于C端显示 |
| 管理员昵称 | VARCHAR(64) | — | NULL | 用于B端显示 |
| 密码 | VARCHAR(32) | — | NULL | — |
| 头像文件ID | VARCHAR(64) | — | NULL | — |
| 用户备注 | TEXT | — | NULL | — |
| 用户状态 | TINYINT | — | NOT NULL | 0-禁用<br>1-启用 |
| 注册时间 | DATETIME | — | NOT NULL | — |

> 管理员和用户我在这里放在一起了,C端的意思是Consumer端,B端的意思是Business端
>一个人(或者一个邮箱/手机号)既可以是一个用户,也可以是一个管理员,但是他在一种身份情况下只可能是一个作用——管理员or用户.

## 会话表

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | NOT NULL | — |
| 会话ID | VARCHAR(64) | UK | — | — |
| 用户ID | VARCHAR(64) | UK | NULL | 为空则未登录 |

> 会话表中「用户ID」字段是否为空，决定了当前会话是否为临时会话（判断依据：指定 ID 的会话是否关联了用户）。

## 用户身份角色关系表

一个用户可有多个身份，也可有多个角色，但一个用户在一个身份中只能有一个角色。

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | NOT NULL | — |
| 用户ID | VARCHAR(64) | FK | NOT NULL | — |
| 身份类型 | TINYINT | FK | NOT NULL | — |
| 角色类型 | TINYINT | FK | NOT NULL | — |

> 通过该表可获取某个用户拥有哪些角色（主要用于访问权限控制）。

## 权限角色关系表（授权表）

描述哪个角色可进行什么操作。

| 字段 | 类型 | 约束 | 空值 | 备注 |
|---|---|---|---|---|
| ID | INT | PK | NOT NULL | — |
| 权限操作 | VARCHAR(255) | NK | NOT NULL | URL |
| 角色类型 | TINYINT | FK | NOT NULL | — |

## 用户关注关系表

描述谁关注了谁。

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 粉丝用户ID | VARCHAR(64) | NK | 自己关注的主播列表 |
| 主播用户ID | VARCHAR(64) | NK | 关注自己的粉丝列表 |
