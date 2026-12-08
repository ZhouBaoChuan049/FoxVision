# 文件接口文档（FileService）

| 项 | 说明 |
|---|---|
| 协议 | Protobuf 3 |
| 包名 | `APIMessage` |
| 服务名 | `FileService` |
| 定义文件 | `FoxVisionServer/Proto/File.proto` |

## 通用字段

**响应通用字段**

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码，0 表示成功 |
| ErrorMessage | string | 错误信息 |

> 图片/视频的上传、下载有两种形态：通过 HTTP 原始请求（无消息体，字段由 URL 解析）与通过 RPC 消息。见各接口说明。

## 接口总览

| # | 方法 | 说明 |
|---|---|---|
| 1 | UploadPhoto | 上传图片（RPC） |
| 2 | DownloadPhoto | 下载图片（RPC） |
| 3 | UploadVideo | 上传视频（HTTP 原始请求） |
| 4 | DownloadVideo | 下载视频（RPC） |

## 接口详情

### 1. UploadPhoto — 上传图片（RPC）

请求 `UploadImageReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| FileInfo | FileInfo | 文件信息 |

响应 `UploadImageRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | UploadImageResult | 结果 |

`UploadImageResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| FileId | string | 文件 ID |

> HTTP 原始上传图片对应 `HttpUploadImageReq` / `HttpUploadImageRsp`（无消息体），路径：`POST /HttpService/uploadPhoto?requestId=xxx&sessionId=xxx`，字段需自行解析。

### 2. DownloadPhoto — 下载图片（RPC）

请求 `DownloadImageReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| FileId | string | 文件 ID |

响应 `DownloadImageRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | FileInfo | 文件信息 |

### 3. UploadVideo — 上传视频（HTTP 原始请求）

请求 `HttpUploadVideoReq`（无消息体）

响应 `HttpUploadVideoRsp`（无消息体）

> 视频上传走 HTTP 原始请求，无正文消息体，字段（`requestId`、`sessionId` 等）由 URL 自行解析。
> 注：`UploadVideoReq` / `UploadVideoResult` / `UploadVideoRsp` 在 Proto 中有定义，但当前服务未使用。

### 4. DownloadVideo — 下载视频（RPC）

请求 `DownloadVideoReq`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| FileId | string | 文件 ID |

响应 `DownloadVideoRsp`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | FileInfo | 文件信息 |

## 数据结构

### FileInfo — 文件信息

| 字段 | 类型 | 说明 |
|---|---|---|
| FileId | string | 文件 ID |
| FileSize | int32 | 文件大小 |
| Uploader | string | 上传者 |
| FileMime | string | MIME 类型 |
| FileData | bytes | 文件二进制数据 |
