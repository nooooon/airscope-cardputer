#include "DataStore.h"

namespace airscope {

bool DataStore::begin() {
  mutex_ = xSemaphoreCreateMutexStatic(&mutexBuffer_);
  return mutex_ != nullptr;
}

void DataStore::update(const ApTable& table, const ChannelScores& scores, const Report& report,
                       uint32_t scanCount, uint16_t lastScanFound, uint32_t nowMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.table = table;
  data_.scores = scores;
  data_.report = report;
  data_.scanCount = scanCount;
  data_.lastScanFound = lastScanFound;
  data_.lastScanMs = nowMs;
  xSemaphoreGive(mutex_);
}

void DataStore::updateSniffer(const ApTable& table, const ChannelScores& scores,
                              const ChannelMetrics* metrics, const Report& report, uint32_t rounds,
                              uint16_t dwellMs, uint32_t droppedFrames, uint32_t nowMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.table = table;
  data_.scores = scores;
  data_.report = report;
  for (size_t i = 0; i < params::kChannelCount; ++i) data_.metrics[i] = metrics[i];
  data_.scanCount = rounds;
  data_.lastScanFound = table.count;
  data_.lastScanMs = nowMs;
  data_.dwellMs = dwellMs;
  data_.droppedFrames = droppedFrames;
  xSemaphoreGive(mutex_);
}

void DataStore::pushWaterfall(const Report& report) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.waterfall.push(report);
  xSemaphoreGive(mutex_);
}

void DataStore::setCurrentChannel(uint8_t channel) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.currentChannel = channel;
  xSemaphoreGive(mutex_);
}

void DataStore::setSnifferDwell(uint16_t requestedDwellMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.sniffer = true;
  data_.requestedDwellMs = requestedDwellMs;
  xSemaphoreGive(mutex_);
}

void DataStore::resetFinder(bool active) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.finder.reset(active);
  xSemaphoreGive(mutex_);
}

void DataStore::noteFinderRssi(int8_t rssi, uint32_t nowMs) {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  data_.finder.addSample(rssi, nowMs);
  xSemaphoreGive(mutex_);
}

void DataStore::snapshot(Snapshot& out) const {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  out = data_;
  xSemaphoreGive(mutex_);
}

}  // namespace airscope
