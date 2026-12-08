# 用户接口文档（UserService）

| 项 | 说明 |
|---|---|
| 协议 | Protobuf 3 |
| 包名 | `APIMessage` |
| 服务名 | `UserService` |
| 定义文件 | `FoxVisionServer/Proto/User.proto` |

## 通用字段

**请求通用字段**

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识（登录后返回） |

**响应通用字段**

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码，0 表示成功 |
| ErrorMessage | string | 错误信息 |

> 各响应除上述通用字段外，可能包含 `Result` 结果字段，见各接口。

## 接口总览

| # | 方法 | 说明 |
|---|---|---|
| 1 | TempLogin | 临时登录 |
| 2 | SessionLogin | 会话登录 |
| 3 | GetEmailCode | 获取邮箱验证码 |
| 4 | EmailCodeLogin | 验证码登录 |
| 5 | PassWordLogin | 密码登录 |
| 6 | Logout | 退出登录 |
| 7 | SetAvatar | 设置用户头像 |
| 8 | SetNickName | 设置用户昵称 |
| 9 | SetPassWord | 设置用户密码 |
| 10 | SetUserStatus | 设置用户状态 |
| 11 | GetUserInfo | 获取用户详细信息 |
| 12 | NewFollow | 新增关注 |
| 13 | DeleteFollow | 取消关注 |
| 14 | NewAdmin | 新增管理员 |
| 15 | DeleteAdmin | 删除管理员 |
| 16 | SetAdmin | 编辑管理员 |
| 17 | GetAdmin | 通过邮箱获取管理员信息 |
| 18 | GetAdminList | 获取管理员列表 |

## 接口详情

### 1. TempLogin — 临时登录

请求 `TempLoginRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |

响应 `TempLoginResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | TempLoginResult | 结果 |

`TempLoginResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| SessionId | string | 会话 ID |

### 2. SessionLogin — 会话登录

请求 `SessionLoginRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |

响应 `SessionLoginResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | SessionLoginResult | 结果 |

`SessionLoginResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| IsGuest | bool | 是否为游客 |

### 3. GetEmailCode — 获取邮箱验证码

请求 `GetEmailCodeRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| Email | string | 用户邮箱 |

响应 `GetEmailCodeResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | GetEmailCodeResult | 结果 |

`GetEmailCodeResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| EmailCodeId | string | 验证码 ID |

### 4. EmailCodeLogin — 验证码登录

请求 `EmailCodeLoginRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| Email | string | 邮箱 |
| VerifyCode | string | 验证码 |
| EmailCodeId | string | 验证码 ID |

响应 `EmailCodeLoginResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 5. PassWordLogin — 密码登录

请求 `PassWordLoginRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserName | string | 用户名 |
| PassWord | string | 密码 |

响应 `PassWordLoginResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 6. Logout — 退出登录

请求 `LogoutRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |

响应 `LogoutResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | LogoutResult | 结果 |

`LogoutResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| SessionId | string | 会话 ID |

### 7. SetAvatar — 设置用户头像

请求 `SetAvatarRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| FileId | string | 头像文件 ID |

响应 `SetAvatarResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 8. SetNickName — 设置用户昵称

请求 `SetNickNameRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| NickName | string | 昵称 |

响应 `SetNickNameResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 9. SetPassWord — 设置用户密码

请求 `SetPassWordRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| PassWord | string | 密码 |

响应 `SetPassWordResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 10. SetUserStatus — 设置用户状态

请求 `SetUserStatusRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 用户 ID |
| UserStatus | int32 | 用户状态（见 UserStatus 枚举） |

响应 `SetUserStatusResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 11. GetUserInfo — 获取用户详细信息

请求 `GetUserInfoRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 用户 ID |

响应 `GetUserInfoResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | GetUserInfoResult | 结果 |

`GetUserInfoResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| UserInfo | UserInfo | 用户信息 |

### 12. NewFollow — 新增关注

请求 `NewFollowRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 被关注用户 ID |

响应 `NewFollowResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 13. DeleteFollow — 取消关注

请求 `DeleteFollowRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 被关注用户 ID |

响应 `DeleteFollowResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 14. NewAdmin — 新增管理员

请求 `NewAdminRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| AdminInfo | AdminInfo | 管理员信息 |

响应 `NewAdminResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 15. DeleteAdmin — 删除管理员

请求 `DeleteAdminRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| UserId | string | 管理员用户 ID |

响应 `DeleteAdminResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 16. SetAdmin — 编辑管理员

请求 `SetAdminRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| AdminInfo | AdminInfo | 管理员信息 |

响应 `SetAdminResponse`（无 Result）

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |

### 17. GetAdmin — 通过邮箱获取管理员信息

请求 `GetAdminRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| Email | string | 管理员邮箱 |

响应 `GetAdminResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | GetAdminResult | 结果 |

`GetAdminResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| AdminInfo | AdminInfo | 管理员信息 |

### 18. GetAdminList — 获取管理员列表

请求 `GetAdminListRequest`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| SessionId | string | 会话标识 |
| PageIndex | int32 | 当前页码（分页查询） |
| PageCount | int32 | 每页数量 |
| UserStatus | int32 | 用户状态（见 UserStatus 枚举） |

响应 `GetAdminListResponse`

| 字段 | 类型 | 说明 |
|---|---|---|
| RequestId | string | 请求唯一标识 |
| ErrorCode | int32 | 错误码 |
| ErrorMessage | string | 错误信息 |
| Result | GetAdminListResult | 结果 |

`GetAdminListResult`

| 字段 | 类型 | 说明 |
|---|---|---|
| TotalCount | int32 | 总数量 |
| AdminList | AdminInfo[] | 管理员列表（数组） |

## 数据结构

### UserInfo — 用户详细信息

| 字段 | 类型 | 说明 |
|---|---|---|
| UserId | string | 用户 ID |
| Email | string | 邮箱 |
| Nickname | string | 昵称 |
| RoleType | int32[] | 角色类型（见 RoleType 枚举） |
| IdentifyType | int32[] | 身份类型（见 IdentityType 枚举） |
| LikeCount | int32 | 获赞数 |
| PlayCount | int32 | 播放数 |
| FollowedCount | int32 | 关注数 |
| FollowerCount | int32 | 粉丝数 |
| UserStatus | int32 | 用户状态（见 UserStatus 枚举） |
| IsFollowing | bool | 是否已关注 |
| UserMemo | string | 用户备注 |
| UserCTime | string | 创建时间 |
| AvatarFileId | string | 头像文件 ID |

### AdminInfo — 管理员信息

| 字段 | 类型 | 说明 |
|---|---|---|
| UserId | string | 用户 ID |
| Nickname | string | 昵称 |
| RoleType | int32 | 角色类型（见 RoleType 枚举） |
| UserStatus | int32 | 用户状态（见 UserStatus 枚举） |
| UserMemo | string | 用户备注 |
| Email | string | 邮箱 |

## 枚举

### RoleType — 角色类型

| 值 | 数值 | 说明 |
|---|---|---|
| ROLE_UNKNOW | 0 | 未知 |
| ROLE_SUPERADMINE | 1 | 超级管理员 |
| ROLE_REGULARADMINE | 2 | 普通管理员 |
| ROLE_REGULARUSER | 3 | 普通用户 |
| ROLE_VISITOR | 4 | 访客 |

### UserStatus — 用户状态

| 值 | 数值 | 说明 |
|---|---|---|
| USERSTATE_UNKNOW | 0 | 未知 |
| USERSTATE_ENABLE | 1 | 启用 |
| USERSTATE_UNABLE | 2 | 禁用 |

### IdentityType — 身份类型

| 值 | 数值 | 说明 |
|---|---|---|
| IDENTITY_UNKONW | 0 | 未知 |
| IDENTITY_CLIENT | 1 | 客户端 |
| IDENTITY_BROWSER | 2 | 浏览器 |
