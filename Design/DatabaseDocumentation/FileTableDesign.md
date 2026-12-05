# 文件管理 — 数据库表设计

> 数据库表设计

文件类型总体分为两类：图片 / 视频，文件最终存储于 FASTDFS 分布式文件系统中。

## 文件元信息表

描述并持久化文件的元信息。

| 字段 | 类型 | 约束 | 备注 |
|---|---|---|---|
| ID | BIGINT UNSIGNED | PK | — |
| 文件ID | VARCHAR(64) | UK | — |
| 上传用户ID | VARCHAR(64) | NK | — |
| 存储路径 | VARCHAR(128) | — | FASTDFS存储ID |
| 文件大小 | INT UNSIGNED | — | — |
| 文件mime | VARCHAR(16) | — | Content-Type |

>这里的文件mime的意思是,我们这个文件的内容的类型,例如:客户端发来的请求类型Content-Type = /image/jpeg ,那么文件mime就可以理解为jpg图片文件.


