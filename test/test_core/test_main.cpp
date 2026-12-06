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
  runRingBufferTests();
  return UNITY_END();
}
