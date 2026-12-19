#ifndef TEST_FRAMEWORK_TESTSEMANTICANALYZERFRAMEWORK_H
#define TEST_FRAMEWORK_TESTSEMANTICANALYZERFRAMEWORK_H

#include "framework/testframework.h"
#include "bond/compiler/semanticanalyzer.h"

#define DEFINE_SEMANTICANALYZER_TEST(testName, scriptName)                    \
  void Validate_ ## testName(                                                 \
    Bond::CompilerErrorBuffer &errorBuffer,                                   \
    Bond::SemanticAnalyzer &analyzer);                                        \
                                                                              \
  void Test_ ## testName()                                                   \
  {                                                                           \
    TestFramework::RunSemanticAnalyzerTest(                                   \
      __FILE__, __LINE__, scriptName, &Validate_ ## testName);                \
  }                                                                           \
                                                                              \
  void Validate_ ## testName(                                                 \
    Bond::CompilerErrorBuffer &errorBuffer,                                   \
    Bond::SemanticAnalyzer &analyzer)                                         \


// Analyzes all of the scripts named by the remaining arguments together.
#define DEFINE_SEMANTICANALYZER_MULTI_TEST(testName, ...)                     \
  void Validate_ ## testName(                                                 \
    Bond::CompilerErrorBuffer &errorBuffer,                                   \
    Bond::SemanticAnalyzer &analyzer);                                        \
                                                                              \
  void Test_ ## testName()                                                   \
  {                                                                           \
    const char *const scriptNames[] = {__VA_ARGS__};                          \
    TestFramework::RunSemanticAnalyzerTest(                                   \
      __FILE__, __LINE__, scriptNames, sizeof(scriptNames) / sizeof(*scriptNames), \
      &Validate_ ## testName);                                                \
  }                                                                           \
                                                                              \
  void Validate_ ## testName(                                                 \
    Bond::CompilerErrorBuffer &errorBuffer,                                   \
    Bond::SemanticAnalyzer &analyzer)                                         \


namespace TestFramework
{

typedef void SemanticAnalyzerValidationFunction(
	Bond::CompilerErrorBuffer &errorBuffer,
	Bond::SemanticAnalyzer &analyzer);

void RunSemanticAnalyzerTest(
	const char *assertFile,
	int assertLine,
	const char *scriptName,
	SemanticAnalyzerValidationFunction *validationFunction);


void RunSemanticAnalyzerTest(
	const char *assertFile,
	int assertLine,
	const char *const *scriptNames,
	size_t numScripts,
	SemanticAnalyzerValidationFunction *validationFunction);

}

#endif
