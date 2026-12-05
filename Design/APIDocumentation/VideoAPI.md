# 视频接口文档（VideoService）

| 项 | 说明 |
|---|---|
| 协议 | Protobuf 3 |
| 包名 | `APIMessage` |
| 服务名 | `VideoService` |
| 定义文件 | `FoxVisionServer/Proto/Video.proto` |

## 通用字段

**请求通用字段**

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |

**响应通用字段**

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码，0 表示成功 |
| ErrorMsg | string | 错误信息 |

> 各响应除上述通用字段外，可能包含 `Result` 结果字段，见各接口。

## 接口总览

| # | 方法 | 说明 |
|---|---|---|
| 1 | NewVideo | 新增视频信息 |
| 2 | RemoveVideo | 删除视频 |
| 3 | JudgeLike | 点赞判断 |
| 4 | SetLike | 点赞操作 |
| 5 | SetPlay | 播放操作 |
| 6 | NewBarrage | 新增视频弹幕 |
| 7 | GetBarrage | 获取视频弹幕列表 |
| 8 | CheckVideo | 视频审核 |
| 9 | SaleVideo | 视频上架 |
| 10 | HaltVideo | 视频下架 |
| 11 | UserVideoList | 获取用户视频列表 |
| 12 | StatusVideoList | 获取状态视频列表 |
| 13 | AllVideoList | 获取主页视频列表 |
| 14 | TypeVideoList | 获取分类视频列表 |
| 15 | TagVideoList | 获取标签视频列表 |
| 16 | KeyVideoList | 获取搜索视频列表 |

## 接口详情

### 1. NewVideo — 新增视频信息

请求 `NewVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoInfo | NewVideoInfo | 视频信息 |

响应 `NewVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 2. RemoveVideo — 删除视频

请求 `RemoveVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `RemoveVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 3. JudgeLike — 点赞判断

请求 `JudgeLikeReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `JudgeLikeRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | JudgeLikeResult | 结果 |

`JudgeLikeResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| IsLike | bool | 是否已点赞 |

### 4. SetLike — 点赞操作

请求 `setLikeReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `setLikeRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 5. SetPlay — 播放操作

请求 `PlayVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `PlayVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 6. NewBarrage — 新增视频弹幕

请求 `newBarrageReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| BarrageInfo | BarrageInfo | 弹幕信息 |

响应 `newBarrageRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 7. GetBarrage — 获取视频弹幕列表

请求 `getBarrageListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `getBarrageListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | getBarrageListResult | 结果 |

`getBarrageListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| BarrageList | BarrageInfo[] | 弹幕列表（数组） |

### 8. CheckVideo — 视频审核

请求 `checkVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |
| CheckResult | bool | 审核结果 |

响应 `checkVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 9. SaleVideo — 视频上架

请求 `saleVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `saleVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 10. HaltVideo — 视频下架

请求 `haltVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoId | string | 视频 ID |

响应 `haltVideoRsp`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |

### 11. UserVideoList — 获取用户视频列表

请求 `userVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 用户 ID |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |
| VideoStatus | int32 | 视频状态（见 VideoStatus 枚举） |

响应 `userVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | userVideoListResult | 结果 |

`userVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| TotalCount | int32 | 总数量 |
| VideoList | VideoInfo[] | 视频列表（数组） |

### 12. StatusVideoList — 获取状态视频列表

请求 `StatusVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoStatus | int32 | 视频状态（见 VideoStatus 枚举） |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |
| LastVideoId | string | 上一页最后一条视频 ID（游标分页） |

响应 `StatusVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | StatusVideoListResult | 结果 |

`StatusVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| TotalCount | int32 | 总数量 |
| VideoList | VideoInfo[] | 视频列表（数组） |

### 13. AllVideoList — 获取主页视频列表

请求 `AllVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |

响应 `AllVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | AllVideoListResult | 结果 |

`AllVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoList | VideoInfo[] | 视频列表（数组） |

### 14. TypeVideoList — 获取分类视频列表

请求 `TypeVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoTypeId | int32 | 视频分类 ID |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |

响应 `TypeVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | TypeVideoListResult | 结果 |

`TypeVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoList | VideoInfo[] | 视频列表（数组） |

### 15. TagVideoList — 获取标签视频列表

请求 `TagVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| VideoTag | int32 | 视频标签 |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |

响应 `TagVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | TagVideoListResult | 结果 |

`TagVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoList | VideoInfo[] | 视频列表（数组） |

### 16. KeyVideoList — 获取搜索视频列表

请求 `keyVideoListReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| SearchKey | string | 搜索关键词 |
| PageIndex | int32 | 当前页码 |
| PageCount | int32 | 每页数量 |

响应 `keyVideoListRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMsg | string | 错误信息 |
| Result | keyVideoListResult | 结果 |

`keyVideoListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoList | VideoInfo[] | 视频列表（数组） |

## 数据结构

### NewVideoInfo — 新增视频信息

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoFileId | string | 视频文件 ID |
| PhotoFileId | string | 封面图文件 ID |
| VideoTitle | string | 视频标题 |
| VideoDesc | string | 视频描述 |
| Duration | int32 | 视频时长 |
| VideoType | int32 | 视频分类 |
| VideoTag | int32[] | 视频标签（数组） |

### VideoInfo — 视频信息

| 字段 | 类型 | 说明 |
|---|---|---|
| VideoId | string | 视频 ID |
| UserId | string | 用户 ID |
| UserAvatarId | string | 用户头像文件 ID |
| Nickname | string | 昵称 |
| VideoType | int32 | 视频分类 |
| VideoTag | int32[] | 视频标签（数组） |
| VideoFileId | string | 视频文件 ID |
| PhotoFileId | string | 封面图文件 ID |
| LikeCount | int32 | 点赞数 |
| PlayCount | int32 | 播放数 |
| VideoSize | int32 | 视频大小 |
| VideoDesc | string | 视频描述 |
| VideoTitle | string | 视频标题 |
| VideoDuration | int32 | 视频时长 |
| VideoUpTime | string | 上传时间 |
| CheckerId | string | 审核人 ID |
| CheckerName | string | 审核人昵称 |
| CheckerAvatar | string | 审核人头像 |
| VideoStatus | int32 | 视频状态（见 VideoStatus 枚举） |

### BarrageInfo — 弹幕信息

| 字段 | 类型 | 说明 |
|---|---|---|
| BarrageId | string | 弹幕 ID |
| UserId | string | 用户 ID |
| VideoId | string | 视频 ID |
| BarrageContent | string | 弹幕内容 |
| BarrageTime | int64 | 弹幕时间（毫秒） |

## 枚举

### VideoStatus — 视频状态

| 值 | 数值 | 说明 |
|---|---|---|
| VIDEO_STATUS_UNKNOWN | 0 | 未知 |
| VIDEO_STATUS_CHECKING | 1 | 等待审核 |
| VIDEO_STATUS_APPROVED | 2 | 审核通过 |
| VIDEO_STATUS_REJECT | 3 | 审核驳回 |
| VIDEO_STATUS_DELISTING | 4 | 已经下架 |
| VIDEO_STATUS_TRANSCODING | 5 | 转码中 |
| VIDEO_STATUS_TRANSCODE_FAILED | 6 | 转码失败 |
