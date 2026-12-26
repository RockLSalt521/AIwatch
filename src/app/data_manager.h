#ifndef AIWATCH_DATA_MANAGER_H
#define AIWATCH_DATA_MANAGER_H

#include "services/storage/storage_service.h"

struct data_manager;

/* 可选存储。打开失败时返回 NULL，调用方仍可继续使用内存中的功能。 */
struct data_manager *data_manager_start(struct watch_preferences *prefs);
void data_manager_settings(struct data_manager *data, struct watch_preferences prefs);
void data_manager_steps(struct data_manager *data, uint32_t steps, uint32_t active_ms);
bool data_manager_goal(struct data_manager *data, unsigned goal);
bool data_manager_take_goal(struct data_manager *data);
/* 只读取缓存，缺页时通知存储线程异步查询。 */
bool data_manager_history(struct data_manager *data, int64_t page, struct health_page *out);
void data_manager_health(struct data_manager *data, uint64_t contact,
                         unsigned bpm, unsigned spo2);
struct storage_snapshot data_manager_read(struct data_manager *data);
void data_manager_stop(struct data_manager *data);

#endif
