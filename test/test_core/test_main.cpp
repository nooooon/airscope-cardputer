// native テストの入口。各ファイルのテストをまとめて実行する。
#include <unity.h>

void runKeyMapTests();
void runScoringTests();
void runApTableTests();
void runOverlapTests();
void runApInfoTests();
void runUtf8Tests();
void runFrameParserTests();
void runIeParserTests();
void runAirtimeTests();
void runStatsTests();
void runRingBufferTests();
void runDisplayMathTests();
void runFixtureTests();
void runReportTests();
void runStationTests();
void runApTrafficTests();
void runHistoryTests();

void setUp() {}
void tearDown() {}

int main(int, char**) {
  UNITY_BEGIN();
  runKeyMapTests();
  runApInfoTests();
  runApTableTests();
  runScoringTests();
  runOverlapTests();
  runUtf8Tests();
  runFrameParserTests();
  runIeParserTests();
  runAirtimeTests();
  runStatsTests();
  runDisplayMathTests();
  runFixtureTests();
  runReportTests();
  runStationTests();
  runApTrafficTests();
  runHistoryTests();
  runRingBufferTests();
  return UNITY_END();
}
