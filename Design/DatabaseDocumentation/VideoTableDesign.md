# 视频管理 — 数据库表设计

> 数据库表设计

## 视频元信息表

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 视频ID | VARCHAR(64) | UK | — |
| 视频文件ID | VARCHAR(64) | — | 用于查找视频文件 |
| 封面文件ID | VARCHAR(64) | — | 用于查找封面文件 |
| 上传用户ID | VARCHAR(64) | FK | 用于查找用户视频 |
| 审核用户ID | VARCHAR(64) | — | — |
| 视频标题 | VARCHAR(255) | — | — |
| 视频简介 | TEXT | — | — |
| 播放量 | INT UNSIGNED | — | — |
| 视频时长 | INT UNSIGNED | — | — |
| 上架时间 | DATETIME | — | — |
| 视频状态 | TINYINT | NK | 0-未知/所有状态<br>1-审核中<br>2-审核通过(上架中)<br>3-审核驳回<br>4-已下架<br>5-转码中<br>6-转码失败 |



## 用户点赞关联表

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 用户ID | VARCHAR(64) | — | — |
| 视频ID | VARCHAR(64) | NK | — |

> 每一个视频的点赞都可以追溯到一个确定的用户

## 视频标签关联表

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 视频ID | VARCHAR(64) | FK | 用于查找视频标签 |
| 标签ID | INT | NK | 用于查找标签视频 |
| 分类ID | INT | NK | 用于查找分类视频 |

## 弹幕信息表

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 弹幕ID | VARCHAR(64) | UK | — |
| 视频ID | VARCHAR(64) | FK | — |
| 用户ID | VARCHAR(64) | — | — |
| 弹幕内容 | VARCHAR(255) | — | — |
| 弹幕时间 | INT | — | 相对起始秒数 |
