#ifndef AIWATCH_DATA_MANAGER_H
#define AIWATCH_DATA_MANAGER_H

#include "services/storage/storage_service.h"

struct data_manager;

/* 可选存储。打开失败时返回 NULL，调用方仍可继续使用内存中的功能。 */
struct data_manager *data_manager_start(struct watch_preferences *prefs);
void data_manager_settings(struct data_manager *data, struct watch_preferences prefs);
void data_manager_steps(struct data_manager *data, uint32_t steps);
void data_manager_health(struct data_manager *data, uint64_t contact,
                         unsigned bpm, unsigned spo2);
struct storage_snapshot data_manager_read(struct data_manager *data);
void data_manager_stop(struct data_manager *data);

#endif
