#include "DataStore.h"

namespace airscope {

bool DataStore::begin() {
  mutex_ = xSemaphoreCreateMutexStatic(&mutexBuffer_);
  return mutex_ != nullptr;
}

void DataStore::update(const ApTable& table, const ChannelScores& scores, uint32_t scanCount,
                       uint16_t lastScanFound, uint32_t nowMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.table = table;
  data_.scores = scores;
  data_.scanCount = scanCount;
  data_.lastScanFound = lastScanFound;
  data_.lastScanMs = nowMs;
  xSemaphoreGive(mutex_);
}

void DataStore::snapshot(Snapshot& out) const {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  out = data_;
  xSemaphoreGive(mutex_);
}

}  // namespace airscope
