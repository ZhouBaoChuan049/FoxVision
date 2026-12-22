# 缓存命中对象丢失主键的bug

## 现象

会话测试第 3 块（更新会话）抛出异常：

```
object not persisted
```

出错位置：

```cpp
// Session.cc
void SessionData::Update(SessionInfo& session){
    ...
    InternalUpdateSessionFromDb(session);   // _Database.update(session)
```


## 复现步骤

1. `Insert` 插入会话 `SessionId-1`：数据库新增成功，主键由 MySQL 自增生成，如 `Id = 3`。
2. `SelectBySid("SessionId-1")`：缓存未命中，查数据库拿到带 `Id = 3` 的对象，并回写缓存。
3. 再次 `SelectBySid("SessionId-1")`：缓存命中，返回对象的 `Id = 0`。
4. `Update(*session)`：ODB 生成 `UPDATE ... WHERE Id = 0`，影响 0 行，抛 `object_not_persisted`。



## 原因

1. `SessionInfo` 的主键 `_Id` 是 ODB 的 `id auto` 列，程序不指定，由数据库生成。

2. 对象有两个来源，只有数据库这个来源会带上主键：

| 来源 | `_Id` |
| :--- | :--- |
| 数据库（`query_one`） | 正确，等于表里的 `Id` |
| 缓存（`hgetall` 后手工构造） | 恒为 0 |

3. 缓存里只写了 `sessionId`、`userId` 两个字段，没写主键。

4. `database::update(obj)` 是按**主键**定位行的：

```sql
UPDATE SessionMetaTable SET ... WHERE Id = 0;   -- 没有这行
```

5. ODB 发现更新影响 0 行，认为该对象从未持久化，抛 `object_not_persisted`。

**结论：缓存保存了业务字段，却漏掉了Mysql的 Update 必需的定位字段（主键）。**