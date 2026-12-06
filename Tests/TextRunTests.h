/*
 * Copyright (C) 2026 Muhammad Tayyab Akram
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */


#ifndef _SHEENBIDI__TEXT_RUN_TESTS_H
#define _SHEENBIDI__TEXT_RUN_TESTS_H

namespace SheenBidi {

class TextRunTests {
public:
    TextRunTests() = default;

    void run();

private:
    void testParagraphs();
    void testParagraphUserInfo();
    void testLevelRuns();
    void testScriptRuns();
    void testUniformRuns();
    void testAttributeRuns();
    void testRunsAcrossParagraphs();
    void testMaxLength();
    void testRunInfoOutputs();
    void testRunsInEditingBatch();
    void testProviderQueriesText();
    void testPointGetters();
    void testVisualRuns();
    void testVisualRunsPartialRange();
    void testVisualRunsEarlyStop();
    void testVisualRunsWithQueries();
};

}

#endif
