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


#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeList.h>
#include <SheenBidi/SBAttributeRegistry.h>
#include <SheenBidi/SBRun.h>
#include <SheenBidi/SBScript.h>
#include <SheenBidi/SBText.h>
#include <SheenBidi/SBTextConfig.h>

#include "TextRunTests.h"

using namespace std;
using namespace SheenBidi;

namespace {

using AttributeValue = uint32_t;

struct Typeface {
    static const AttributeValue Serif;
    static const AttributeValue SansSerif;
};

const AttributeValue Typeface::Serif = 1;
const AttributeValue Typeface::SansSerif = 2;

struct AttributeName {
    static constexpr auto Typeface = "typeface";
    static constexpr auto Color = "color";
};

const vector<SBAttributeInfo> TestAttributes = {
    {AttributeName::Typeface, 1, SBAttributeScopeCharacter},
    {AttributeName::Color, 2, SBAttributeScopeCharacter}
};

struct LevelRun {
    SBUInteger offset;
    SBUInteger length;
    SBLevel level;

    bool operator==(const LevelRun &other) const {
        return offset == other.offset && length == other.length && level == other.level;
    }
};

struct ScriptRun {
    SBUInteger offset;
    SBUInteger length;
    SBScript script;

    bool operator==(const ScriptRun &other) const {
        return offset == other.offset && length == other.length && script == other.script;
    }
};

struct UniformRun {
    SBUInteger offset;
    SBUInteger length;
    SBLevel level;
    SBScript script;
    AttributeValue typeface;

    bool operator==(const UniformRun &other) const {
        return offset == other.offset && length == other.length && level == other.level
            && script == other.script && typeface == other.typeface;
    }
};

struct VisualRun {
    SBUInteger offset;
    SBUInteger length;
    SBLevel level;

    bool operator==(const VisualRun &other) const {
        return offset == other.offset && length == other.length && level == other.level;
    }
};

template <class String>
SBMutableTextRef createText(const String &string, SBStringEncoding encoding,
    SBLevel baseLevel = SBLevelDefaultLTR, bool withRegistry = false) {
    auto config = SBTextConfigCreate();
    SBTextConfigSetBaseLevel(config, baseLevel);

    if (withRegistry) {
        auto registry = SBAttributeRegistryCreate(TestAttributes.data(), TestAttributes.size(),
            sizeof(AttributeValue), nullptr);
        SBTextConfigSetAttributeRegistry(config, registry);
        SBAttributeRegistryRelease(registry);
    }

    auto text = SBTextCreateMutable(encoding, config);
    SBTextAppendCodeUnits(text, string.data(), string.length());

    SBTextConfigRelease(config);

    return text;
}

SBMutableTextRef createText8(const string &string, SBLevel baseLevel = SBLevelDefaultLTR) {
    return createText(string, SBStringEncodingUTF8, baseLevel);
}

SBMutableTextRef createText16(const u16string &string, SBLevel baseLevel = SBLevelDefaultLTR,
    bool withRegistry = false) {
    return createText(string, SBStringEncodingUTF16, baseLevel, withRegistry);
}

SBMutableTextRef createText32(const u32string &string) {
    return createText(string, SBStringEncodingUTF32);
}

SBUInteger getRunLength(SBTextRef text, SBUInteger index, SBUInteger maxLength,
    SBTextRunBoundary boundaries, const SBAttributeFilter *filter = nullptr) {
    return SBTextGetRunInfo(text, index, maxLength, boundaries, filter,
        nullptr, nullptr, nullptr);
}

/**
 * Walks [offset, offset + length) run by run, the way a layout pass would, checking that every
 * run is a non-empty part of the window.
 */
vector<pair<SBUInteger, SBUInteger>> collectRuns(SBTextRef text, SBUInteger offset,
    SBUInteger length, SBTextRunBoundary boundaries, const SBAttributeFilter *filter = nullptr) {
    vector<pair<SBUInteger, SBUInteger>> runs;
    SBUInteger index = offset;
    SBUInteger end = offset + length;

    while (index < end) {
        auto runLength = getRunLength(text, index, end - index, boundaries, filter);
        assert(runLength >= 1 && runLength <= end - index);

        runs.emplace_back(index, runLength);
        index += runLength;
    }

    return runs;
}

vector<LevelRun> collectLevelRuns(SBTextRef text, SBUInteger offset, SBUInteger length) {
    vector<LevelRun> runs;

    for (const auto &run : collectRuns(text, offset, length,
            SBTextRunBoundaryParagraph | SBTextRunBoundaryLevel)) {
        SBLevel level = SBLevelInvalid;
        SBTextGetRunInfo(text, run.first, run.second,
            SBTextRunBoundaryParagraph | SBTextRunBoundaryLevel, nullptr, &level, nullptr, nullptr);

        for (auto i = run.first; i < run.first + run.second; i++) {
            assert(SBTextGetResolvedLevelAtIndex(text, i) == level);
        }

        runs.push_back({run.first, run.second, level});
    }

    return runs;
}

vector<LevelRun> collectLevelRuns(SBTextRef text) {
    return collectLevelRuns(text, 0, SBTextGetCodeUnitCount(text));
}

vector<ScriptRun> collectScriptRuns(SBTextRef text, SBUInteger offset, SBUInteger length) {
    vector<ScriptRun> runs;

    for (const auto &run : collectRuns(text, offset, length,
            SBTextRunBoundaryParagraph | SBTextRunBoundaryScript)) {
        SBScript script = SBScriptNil;
        SBTextGetRunInfo(text, run.first, run.second,
            SBTextRunBoundaryParagraph | SBTextRunBoundaryScript, nullptr,
            nullptr, &script, nullptr);

        for (auto i = run.first; i < run.first + run.second; i++) {
            assert(SBTextGetScriptAtIndex(text, i) == script);
        }

        runs.push_back({run.first, run.second, script});
    }

    return runs;
}

vector<ScriptRun> collectScriptRuns(SBTextRef text) {
    return collectScriptRuns(text, 0, SBTextGetCodeUnitCount(text));
}

vector<UniformRun> collectUniformRuns(SBTextRef text, SBUInteger offset, SBUInteger length,
    const SBAttributeFilter *filter) {
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = registry
        ? SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface)
        : SBAttributeIDNone;
    auto attributes = SBAttributeListCreate();
    vector<UniformRun> runs;
    SBUInteger index = offset;
    SBUInteger end = offset + length;

    // A single call reports the length, the level, the script and the attributes of each run.
    while (index < end) {
        SBLevel level = SBLevelInvalid;
        SBScript script = SBScriptNil;
        AttributeValue typefaceValue = 0;

        auto runLength = SBTextGetRunInfo(text, index, end - index, SBTextRunBoundaryAll, filter,
            &level, &script, attributes);
        assert(runLength >= 1 && runLength <= end - index);
        assert(level == SBTextGetResolvedLevelAtIndex(text, index));
        assert(script == SBTextGetScriptAtIndex(text, index));

        auto value = SBAttributeListGetValue(attributes, typeface);
        if (value) {
            typefaceValue = *static_cast<const AttributeValue *>(value);
        }

        runs.push_back({index, runLength, level, script, typefaceValue});
        index += runLength;
    }

    SBAttributeListRelease(attributes);

    return runs;
}

vector<UniformRun> collectUniformRuns(SBTextRef text, const SBAttributeFilter *filter = nullptr) {
    return collectUniformRuns(text, 0, SBTextGetCodeUnitCount(text), filter);
}

SBBoolean appendVisualRun(const SBRun *run, void *info) {
    auto runs = static_cast<vector<VisualRun> *>(info);
    runs->push_back({run->offset, run->length, run->level});
    return SBTrue;
}

vector<VisualRun> collectVisualRuns(SBTextRef text, SBUInteger offset, SBUInteger length) {
    vector<VisualRun> runs;
    SBTextEnumerateVisualRuns(text, offset, length, appendVisualRun, &runs);
    return runs;
}

vector<VisualRun> collectVisualRuns(SBTextRef text) {
    return collectVisualRuns(text, 0, SBTextGetCodeUnitCount(text));
}

}

void TextRunTests::run() {
    testParagraphs();
    testParagraphUserInfo();
    testLevelRuns();
    testScriptRuns();
    testUniformRuns();
    testAttributeRuns();
    testRunsAcrossParagraphs();
    testMaxLength();
    testRunInfoOutputs();
    testRunsInEditingBatch();
    testProviderQueriesText();
    testPointGetters();
    testVisualRuns();
    testVisualRunsPartialRange();
    testVisualRunsEarlyStop();
    testVisualRunsWithQueries();
}

void TextRunTests::testParagraphs() {
    // Walking paragraphs by jumping from one paragraph's end to the next.
    {
        auto text = createText8("First\nSecond\nThird");
        vector<pair<SBUInteger, SBUInteger>> paragraphs;
        SBUInteger index = 0;

        while (index < SBTextGetCodeUnitCount(text)) {
            SBParagraphInfo info;
            SBTextGetParagraphInfo(text, index, &info);

            assert(info.offset <= index && index < info.offset + info.length);
            assert(info.baseLevel == 0);
            assert(info.userInfo == nullptr);

            paragraphs.emplace_back(info.offset, info.length);
            index = info.offset + info.length;
        }

        assert((paragraphs == vector<pair<SBUInteger, SBUInteger>>{{0, 6}, {6, 7}, {13, 5}}));

        // Any code unit of a paragraph reports the same paragraph.
        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, 10, &info);
        assert(info.offset == 6 && info.length == 7);

        SBTextRelease(text);
    }

    // An explicit base level is reported for every paragraph.
    {
        auto text = createText8("RTL\nLTR", 1);
        SBParagraphInfo info;

        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.baseLevel == 1);

        SBTextGetParagraphInfo(text, 4, &info);
        assert(info.baseLevel == 1);

        SBTextRelease(text);
    }

    // A default base level is resolved per paragraph.
    {
        auto text = createText8("A\n\xD8\xA8\nC");
        SBParagraphInfo info;

        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.baseLevel == 0);

        SBTextGetParagraphInfo(text, 2, &info);
        assert(info.baseLevel == 1);

        SBTextGetParagraphInfo(text, 5, &info);
        assert(info.baseLevel == 0);

        SBTextRelease(text);
    }

    // Paragraph parts of a window are found with the paragraph boundary alone.
    {
        auto text = createText8("One\nTwo\nThree\nFour");
        auto parts = collectRuns(text, 4, 9, SBTextRunBoundaryParagraph);

        assert((parts == vector<pair<SBUInteger, SBUInteger>>{{4, 4}, {8, 5}}));

        SBTextRelease(text);
    }
}

void TextRunTests::testParagraphUserInfo() {
    struct UserInfoValue {
        int refcount;
        int tag;
    };

    int tagCounter = 0;
    SBParagraphUserInfoProtocol protocol = {
        [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
            auto counter = static_cast<int *>(context);
            return new UserInfoValue{ 0, ++(*counter) };
        },
        [](const void *value) -> const void * {
            auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
            v->refcount++;
            return value;
        },
        [](const void *value) {
            auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
            v->refcount--;
            if (v->refcount == 0) {
                delete v;
            }
        }
    };

    auto config = SBTextConfigCreate();
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &tagCounter);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    string content = "First\nSecond\nThird";
    SBTextAppendCodeUnits(text, content.c_str(), content.length());

    // Every paragraph is provided with a distinct value.
    vector<const void *> seen;
    SBUInteger index = 0;

    while (index < SBTextGetCodeUnitCount(text)) {
        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, index, &info);

        assert(info.userInfo != nullptr);
        seen.push_back(info.userInfo);

        index = info.offset + info.length;
    }

    assert(seen.size() == 3);
    assert(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != seen[2]);
    assert(tagCounter == 3);

    // Querying again reports the stored value instead of providing a new one.
    SBParagraphInfo info;
    SBTextGetParagraphInfo(text, 2, &info);
    assert(info.userInfo == seen[0]);
    assert(tagCounter == 3);

    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextRunTests::testLevelRuns() {
    {
        auto text = createText16(u"Hello");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 5, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"طیب");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 3, 1}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"ABابCD");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 2, 0}, {2, 2, 1}, {4, 2, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"AB\nاب\nCD");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 3, 0}, {3, 3, 1}, {6, 2, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"Aا1بB");
        assert((collectLevelRuns(text) == vector<LevelRun>{
            {0, 1, 0}, {1, 1, 1}, {2, 1, 2}, {3, 1, 1}, {4, 1, 0}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"ABאב12ابCD");
        assert((collectLevelRuns(text) == vector<LevelRun>{
            {0, 2, 0}, {2, 2, 1}, {4, 2, 2}, {6, 2, 1}, {8, 2, 0}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"A");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 1, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"123");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 3, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u" \t\n");
        assert((collectLevelRuns(text) == vector<LevelRun>{{0, 3, 0}}));
        SBTextRelease(text);
    }
}

void TextRunTests::testScriptRuns() {
    {
        auto text = createText32(U"Hello");
        assert((collectScriptRuns(text) == vector<ScriptRun>{{0, 5, SBScriptLATN}}));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"عدد");
        assert((collectScriptRuns(text) == vector<ScriptRun>{{0, 3, SBScriptARAB}}));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"ABابकख");
        assert((collectScriptRuns(text) == vector<ScriptRun>{
            {0, 2, SBScriptLATN}, {2, 2, SBScriptARAB}, {4, 2, SBScriptDEVA}
        }));
        SBTextRelease(text);
    }
    // Common and inherited characters merge with the surrounding scripts.
    {
        auto text = createText32(U"A123ا.,!क");
        for (const auto &run : collectScriptRuns(text)) {
            assert(run.script != SBScriptZYYY && run.script != SBScriptNil);
        }
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"Áا̂क");
        for (const auto &run : collectScriptRuns(text)) {
            assert(run.script != SBScriptZINH && run.script != SBScriptNil);
        }
        SBTextRelease(text);
    }
    // Windows that start and end inside paragraphs.
    {
        auto text = createText32(U"AB\n12\nاب́\n");

        assert((collectScriptRuns(text, 1, 3) == vector<ScriptRun>{
            {1, 2, SBScriptLATN}, {3, 1, SBScriptZYYY}
        }));
        assert((collectScriptRuns(text, 4, 6) == vector<ScriptRun>{
            {4, 2, SBScriptZYYY}, {6, 4, SBScriptARAB}
        }));

        SBTextRelease(text);
    }
    // A window starting in the middle of a paragraph sees the scripts of its own code units.
    {
        auto text = createText32(U"Hello שלום world");
        assert((collectScriptRuns(text, 6, 10) == vector<ScriptRun>{
            {6, 5, SBScriptHEBR}, {11, 5, SBScriptLATN}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"A");
        assert((collectScriptRuns(text) == vector<ScriptRun>{{0, 1, SBScriptLATN}}));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"123");
        assert((collectScriptRuns(text) == vector<ScriptRun>{{0, 3, SBScriptZYYY}}));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"́̂̃");
        assert((collectScriptRuns(text) == vector<ScriptRun>{{0, 3, SBScriptZYYY}}));
        SBTextRelease(text);
    }
    {
        auto text = createText32(U"AB12اب, कख́CD");
        assert((collectScriptRuns(text) == vector<ScriptRun>{
            {0, 4, SBScriptLATN}, {4, 4, SBScriptARAB}, {8, 3, SBScriptDEVA}, {11, 2, SBScriptLATN}
        }));
        SBTextRelease(text);
    }
}

void TextRunTests::testUniformRuns() {
    {
        auto text = createText16(u"Hello", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text) == vector<UniformRun>{{0, 5, 0, SBScriptLATN, 0}}));
        SBTextRelease(text);
    }
    // Level and script boundaries coincide.
    {
        auto text = createText16(u"ABابCD", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text) == vector<UniformRun>{
            {0, 2, 0, SBScriptLATN, 0}, {2, 2, 1, SBScriptARAB, 0}, {4, 2, 0, SBScriptLATN, 0}
        }));
        SBTextRelease(text);
    }
    // Only the script changes.
    {
        auto text = createText16(u"ABकख", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text) == vector<UniformRun>{
            {0, 2, 0, SBScriptLATN, 0}, {2, 2, 0, SBScriptDEVA, 0}
        }));
        SBTextRelease(text);
    }
    // An attribute change splits a run that is uniform in level and script.
    {
        const char16_t codeUnits[] = {
            u'H', u'e', u'l', u'l', u'o', u' ',
            0x05E9, 0x05DC, 0x05D5, 0x05DD,
            u' ', u'w', u'o', u'r', u'l', u'd'
        };
        auto text = createText16(u16string(codeUnits, 16), SBLevelDefaultLTR, true);
        auto registry = SBTextGetAttributeRegistry(text);
        auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

        SBTextSetAttribute(text, 0, 8, typeface, &Typeface::Serif);
        SBTextSetAttribute(text, 8, 8, typeface, &Typeface::SansSerif);

        SBAttributeFilter filter = { typeface, SBAttributeGroupNone, SBAttributeScopeAny };
        assert((collectUniformRuns(text, &filter) == vector<UniformRun>{
            {0, 6, 0, SBScriptLATN, Typeface::Serif},
            {6, 2, 1, SBScriptHEBR, Typeface::Serif},
            {8, 2, 1, SBScriptHEBR, Typeface::SansSerif},
            {10, 1, 0, SBScriptHEBR, Typeface::SansSerif},
            {11, 5, 0, SBScriptLATN, Typeface::SansSerif}
        }));

        SBTextRelease(text);
    }
    // A paragraph break ends a run even if everything else stays the same.
    {
        auto text = createText16(u"AB\nCD", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text) == vector<UniformRun>{
            {0, 3, 0, SBScriptLATN, 0}, {3, 2, 0, SBScriptLATN, 0}
        }));
        SBTextRelease(text);
    }
    // A window inside a single run.
    {
        auto text = createText16(u"ABCDEF", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text, 2, 3, nullptr) == vector<UniformRun>{
            {2, 3, 0, SBScriptLATN, 0}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"123", SBLevelDefaultLTR, true);
        assert((collectUniformRuns(text) == vector<UniformRun>{{0, 3, 0, SBScriptZYYY, 0}}));
        SBTextRelease(text);
    }
    // Paragraph, level, script and attribute boundaries combined.
    {
        const char16_t codeUnits[] = {
            u'A', u'B', 0x05D0, 0x05D1, u'C', u'D', u'\n', u'E', u'F'
        };
        auto text = createText16(u16string(codeUnits, 9), SBLevelDefaultLTR, true);
        auto registry = SBTextGetAttributeRegistry(text);
        auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

        SBTextSetAttribute(text, 0, 5, typeface, &Typeface::Serif);
        SBTextSetAttribute(text, 5, 4, typeface, &Typeface::SansSerif);

        SBAttributeFilter filter = { typeface, SBAttributeGroupNone, SBAttributeScopeAny };
        assert((collectUniformRuns(text, &filter) == vector<UniformRun>{
            {0, 2, 0, SBScriptLATN, Typeface::Serif},
            {2, 2, 1, SBScriptHEBR, Typeface::Serif},
            {4, 1, 0, SBScriptLATN, Typeface::Serif},
            {5, 2, 0, SBScriptLATN, Typeface::SansSerif},
            {7, 2, 0, SBScriptLATN, Typeface::SansSerif}
        }));

        SBTextRelease(text);
    }
}

void TextRunTests::testAttributeRuns() {
    auto text = createText16(u"ABCDEF", SBLevelDefaultLTR, true);
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

    SBTextSetAttribute(text, 0, 3, typeface, &Typeface::Serif);
    SBTextSetAttribute(text, 3, 3, typeface, &Typeface::SansSerif);

    // Filtering by ID splits at the attribute change.
    SBAttributeFilter idFilter = { typeface, SBAttributeGroupNone, SBAttributeScopeAny };
    assert((collectRuns(text, 0, 6, SBTextRunBoundaryAttribute, &idFilter)
        == vector<pair<SBUInteger, SBUInteger>>{{0, 3}, {3, 3}}));
    assert((collectUniformRuns(text, &idFilter) == vector<UniformRun>{
        {0, 3, 0, SBScriptLATN, Typeface::Serif}, {3, 3, 0, SBScriptLATN, Typeface::SansSerif}
    }));

    // A group that was never set yields one run without attributes.
    SBAttributeFilter groupFilter = { SBAttributeIDNone, 2, SBAttributeScopeCharacter };
    assert((collectRuns(text, 0, 6, SBTextRunBoundaryAttribute, &groupFilter)
        == vector<pair<SBUInteger, SBUInteger>>{{0, 6}}));

    auto attributes = SBAttributeListCreate();
    SBTextGetAttributes(text, 0, &groupFilter, attributes, nullptr, nullptr);
    assert(SBAttributeListGetCount(attributes) == 0);
    SBAttributeListRelease(attributes);

    // Without the attribute boundary, the attributes don't matter.
    assert((collectRuns(text, 0, 6, SBTextRunBoundaryLevel | SBTextRunBoundaryScript, &idFilter)
        == vector<pair<SBUInteger, SBUInteger>>{{0, 6}}));

    // The single attribute getter reads in place, and reports the range of the stored value.
    SBUInteger effectiveOffset = SBUInteger(-1);
    SBUInteger effectiveLength = 0;
    auto value = SBTextGetAttributeAtIndex(text, 4, typeface, &effectiveOffset, &effectiveLength);
    assert(value != nullptr);
    assert(*static_cast<const AttributeValue *>(value) == Typeface::SansSerif);
    assert(effectiveOffset == 3 && effectiveLength == 3);

    // An attribute that is not set has no value over the range.
    auto color = SBAttributeRegistryGetAttributeID(registry, AttributeName::Color);
    effectiveOffset = SBUInteger(-1);
    effectiveLength = 0;
    value = SBTextGetAttributeAtIndex(text, 1, color, &effectiveOffset, &effectiveLength);
    assert(value == nullptr);
    assert(effectiveOffset == 0 && effectiveLength == 3);

    SBTextRelease(text);
}

void TextRunTests::testRunsAcrossParagraphs() {
    // Without the paragraph boundary, a run continues while every requested property stays.
    {
        auto text = createText16(u"AB\nCD", SBLevelDefaultLTR, true);
        auto levelAndScript = SBTextRunBoundaryLevel | SBTextRunBoundaryScript;

        assert(getRunLength(text, 0, 5, levelAndScript, nullptr) == 5);
        assert(getRunLength(text, 1, 4, levelAndScript, nullptr) == 4);
        assert(getRunLength(text, 0, 5, levelAndScript | SBTextRunBoundaryParagraph,
            nullptr) == 3);
        assert(getRunLength(text, 0, 5, SBTextRunBoundaryAttribute, nullptr) == 5);
        assert(getRunLength(text, 0, 5, 0, nullptr) == 5);

        SBTextRelease(text);
    }
    // ... and stops where one of them changes in a later paragraph.
    {
        auto text = createText16(u"AB\nCD\nאב");

        assert(getRunLength(text, 0, 8, SBTextRunBoundaryLevel, nullptr) == 6);
        assert(getRunLength(text, 0, 8, SBTextRunBoundaryScript, nullptr) == 6);
        assert(getRunLength(text, 6, 2, SBTextRunBoundaryLevel, nullptr) == 2);

        SBTextRelease(text);
    }
    // Attribute runs cross paragraphs unless the paragraph boundary is requested.
    {
        auto text = createText16(u"AB\nCD\nEF", SBLevelDefaultLTR, true);
        auto registry = SBTextGetAttributeRegistry(text);
        auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

        SBTextSetAttribute(text, 1, 6, typeface, &Typeface::Serif);

        assert(getRunLength(text, 1, 7, SBTextRunBoundaryAttribute, nullptr) == 6);
        assert(getRunLength(text, 1, 7,
            SBTextRunBoundaryAttribute | SBTextRunBoundaryParagraph, nullptr) == 2);

        SBTextRelease(text);
    }
}

void TextRunTests::testMaxLength() {
    auto text = createText16(u"ABCDEF\nGH", SBLevelDefaultLTR, true);
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

    SBTextSetAttribute(text, 0, 9, typeface, &Typeface::Serif);

    // The run never reaches past the bound.
    assert(getRunLength(text, 0, 1, SBTextRunBoundaryAll, nullptr) == 1);
    assert(getRunLength(text, 0, 4, SBTextRunBoundaryAll, nullptr) == 4);
    assert(getRunLength(text, 2, 3, SBTextRunBoundaryAttribute, nullptr) == 3);
    assert(getRunLength(text, 0, 8, SBTextRunBoundaryLevel, nullptr) == 8);

    // A nearer change still wins.
    assert(getRunLength(text, 0, 9, SBTextRunBoundaryAll, nullptr) == 7);

    // A bound reaching past the end of the text is clamped.
    assert(getRunLength(text, 7, 100, SBTextRunBoundaryAll, nullptr) == 2);
    assert(getRunLength(text, 0, SBUInteger(-1), SBTextRunBoundaryAttribute, nullptr) == 9);
    assert(getRunLength(text, 8, SBUInteger(-1), SBTextRunBoundaryAll, nullptr) == 1);

    // A window walked run by run stays inside the window.
    SBAttributeFilter filter = { typeface, SBAttributeGroupNone, SBAttributeScopeAny };
    assert((collectRuns(text, 1, 7, SBTextRunBoundaryAll, &filter)
        == vector<pair<SBUInteger, SBUInteger>>{{1, 6}, {7, 1}}));

    SBTextRelease(text);
}

void TextRunTests::testRunInfoOutputs() {
    const char16_t codeUnits[] = { u'A', u'B', 0x05D0, 0x05D1, u'C', u'D' };
    auto text = createText16(u16string(codeUnits, 6), SBLevelDefaultLTR, true);
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);
    auto color = SBAttributeRegistryGetAttributeID(registry, AttributeName::Color);
    const AttributeValue red = 7;

    SBTextSetAttribute(text, 0, 3, typeface, &Typeface::Serif);
    SBTextSetAttribute(text, 0, 6, color, &red);

    auto list = SBAttributeListCreate();
    SBLevel level = SBLevelInvalid;
    SBScript script = SBScriptNil;

    // The level and script are reported for the first code unit when their boundary isn't asked.
    assert(SBTextGetRunInfo(text, 1, 5, SBTextRunBoundaryAttribute, nullptr,
        &level, &script, list) == 2);
    assert(level == 0 && script == SBScriptLATN);
    assert(SBAttributeListGetCount(list) == 2);

    // So are the filtered attributes when the attribute boundary isn't asked.
    SBAttributeFilter colorFilter = { color, SBAttributeGroupNone, SBAttributeScopeAny };
    assert(SBTextGetRunInfo(text, 2, 4, SBTextRunBoundaryLevel, &colorFilter,
        &level, &script, list) == 2);
    assert(level == 1 && script == SBScriptHEBR);
    assert(SBAttributeListGetCount(list) == 1);
    assert(*static_cast<const AttributeValue *>(SBAttributeListGetValue(list, color)) == red);

    // With the attribute boundary, the filtered attributes stay the same over the whole run.
    assert(SBTextGetRunInfo(text, 0, 6, SBTextRunBoundaryAttribute, &colorFilter,
        nullptr, nullptr, list) == 6);
    assert(SBAttributeListGetCount(list) == 1);

    // Without any boundary, the run reaches the bound.
    assert(SBTextGetRunInfo(text, 4, 6, 0, nullptr, &level, &script, nullptr) == 2);
    assert(level == 0 && script == SBScriptLATN);

    SBAttributeListRelease(list);
    SBTextRelease(text);
}

void TextRunTests::testRunsInEditingBatch() {
    auto text = createText16(u"AB\nCD", SBLevelDefaultLTR, true);
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);
    const char16_t appended[] = { u'\n', 0x05D0, 0x05D1 };

    auto list = SBAttributeListCreate();
    SBLevel level = 0;
    SBScript script = SBScriptLATN;

    SBTextBeginEditing(text);
    SBTextAppendCodeUnits(text, appended, 3);
    SBTextSetAttribute(text, 1, 6, typeface, &Typeface::Serif);

    // Attributes and paragraph boundaries are current in a batch, while levels and scripts are not.
    assert(SBTextGetRunInfo(text, 1, 7, SBTextRunBoundaryAttribute, nullptr,
        &level, &script, list) == 6);
    assert(level == SBLevelInvalid && script == SBScriptNil);
    assert(SBAttributeListGetCount(list) == 1);
    assert(SBTextGetRunInfo(text, 4, 4, SBTextRunBoundaryParagraph, nullptr,
        nullptr, nullptr, nullptr) == 2);
    assert(SBTextGetRunInfo(text, 6, 2, SBTextRunBoundaryParagraph | SBTextRunBoundaryAttribute,
        nullptr, nullptr, nullptr, nullptr) == 1);

    SBTextEndEditing(text);

    // Once the batch ends, levels and scripts are resolved.
    assert(SBTextGetRunInfo(text, 6, 2, SBTextRunBoundaryLevel, nullptr,
        &level, &script, nullptr) == 2);
    assert(level == 1 && script == SBScriptHEBR);

    SBAttributeListRelease(list);
    SBTextRelease(text);
}

void TextRunTests::testProviderQueriesText() {
    struct Probe {
        vector<SBLevel> lastLevels;
        vector<SBLevel> paragraphLevels;
    };

    // The provider reads its own paragraph and the last code unit of the text.
    SBParagraphUserInfoProtocol protocol = {
        [](SBTextRef text, SBUInteger offset, SBUInteger length, void *context) -> const void * {
            auto probe = static_cast<Probe *>(context);
            auto lastIndex = SBTextGetCodeUnitCount(text) - 1;
            SBLevel lastLevel = SBLevelInvalid;
            SBLevel paragraphLevel = SBLevelInvalid;
            SBParagraphInfo info;

            SBTextGetParagraphInfo(text, offset, &info);
            assert(info.offset == offset && info.length == length);

            SBTextGetRunInfo(text, lastIndex, 1, SBTextRunBoundaryAll, nullptr,
                &lastLevel, nullptr, nullptr);
            SBTextGetRunInfo(text, offset, length, SBTextRunBoundaryLevel, nullptr,
                &paragraphLevel, nullptr, nullptr);

            probe->lastLevels.push_back(lastLevel);
            probe->paragraphLevels.push_back(paragraphLevel);

            return context;
        },
        nullptr,
        nullptr
    };

    Probe probe;
    auto config = SBTextConfigCreate();
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &probe);

    auto text = SBTextCreateMutable(SBStringEncodingUTF16, config);

    // At the end of a batch, every paragraph is analyzed before any user info is provided.
    const char16_t batch[] = { u'A', u'B', u'\n', 0x05D0, 0x05D1 };
    SBTextBeginEditing(text);
    SBTextAppendCodeUnits(text, batch, 5);
    SBTextEndEditing(text);

    assert((probe.lastLevels == vector<SBLevel>{1, 1}));
    assert((probe.paragraphLevels == vector<SBLevel>{0, 1}));

    // The same holds for an edit outside a batch.
    const char16_t edit[] = { u'\n', u'C', u'D' };
    auto callCount = probe.lastLevels.size();
    SBTextAppendCodeUnits(text, edit, 3);

    assert(probe.lastLevels.size() > callCount);
    for (auto i = callCount; i < probe.lastLevels.size(); i++) {
        assert(probe.lastLevels[i] == 0);
    }
    assert(probe.paragraphLevels.back() == 0);

    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextRunTests::testPointGetters() {
    auto text = createText16(u"Aא 1\nक");
    SBLevel levels[6];
    SBScript scripts[6];

    SBTextGetResolvedLevels(text, 0, 6, levels);
    SBTextGetScripts(text, 0, 6, scripts);

    for (SBUInteger i = 0; i < 6; i++) {
        assert(SBTextGetResolvedLevelAtIndex(text, i) == levels[i]);
        assert(SBTextGetScriptAtIndex(text, i) == scripts[i]);
    }

    assert(SBTextGetResolvedLevelAtIndex(text, 1) == 1);
    assert(SBTextGetScriptAtIndex(text, 1) == SBScriptHEBR);
    assert(SBTextGetScriptAtIndex(text, 5) == SBScriptDEVA);

    SBTextRelease(text);
}

void TextRunTests::testVisualRuns() {
    {
        auto text = createText16(u"");
        assert(collectVisualRuns(text).empty());
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"Hello");
        assert((collectVisualRuns(text) == vector<VisualRun>{{0, 5, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"عدل");
        assert((collectVisualRuns(text) == vector<VisualRun>{{0, 3, 1}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"ABابCD");
        assert((collectVisualRuns(text) == vector<VisualRun>{{0, 2, 0}, {2, 2, 1}, {4, 2, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"Aا1بB");
        assert((collectVisualRuns(text) == vector<VisualRun>{
            {0, 1, 0}, {3, 1, 1}, {2, 1, 2}, {1, 1, 1}, {4, 1, 0}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"ABאב12اب");
        assert((collectVisualRuns(text) == vector<VisualRun>{
            {0, 2, 0}, {6, 2, 1}, {4, 2, 2}, {2, 2, 1}
        }));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"A");
        assert((collectVisualRuns(text) == vector<VisualRun>{{0, 1, 0}}));
        SBTextRelease(text);
    }
    {
        auto text = createText16(u"123");
        assert((collectVisualRuns(text) == vector<VisualRun>{{0, 3, 0}}));
        SBTextRelease(text);
    }
    // An empty line visits nothing.
    {
        auto text = createText16(u"ABC");
        assert(collectVisualRuns(text, 1, 0).empty());
        SBTextRelease(text);
    }
}

void TextRunTests::testVisualRunsPartialRange() {
    auto text = createText16(u"AB\nאב\n12\nاب\n");

    // Starting in a left-to-right paragraph: paragraph parts in logical order.
    assert((collectVisualRuns(text, 1, 6) == vector<VisualRun>{
        {1, 2, 0}, {3, 3, 1}, {6, 1, 0}
    }));

    // Starting in a right-to-left paragraph: paragraph parts from last to first.
    assert((collectVisualRuns(text, 3, 6) == vector<VisualRun>{
        {6, 3, 0}, {3, 3, 1}
    }));
    assert((collectVisualRuns(text, 4, 6) == vector<VisualRun>{
        {9, 1, 1}, {6, 3, 0}, {4, 2, 1}
    }));

    SBTextRelease(text);
}

void TextRunTests::testVisualRunsEarlyStop() {
    struct StopState {
        size_t limit;
        vector<VisualRun> runs;
    };

    auto stopAfterLimit = [](const SBRun *run, void *info) -> SBBoolean {
        auto state = static_cast<StopState *>(info);
        state->runs.push_back({run->offset, run->length, run->level});
        return state->runs.size() < state->limit ? SBTrue : SBFalse;
    };

    auto text = createText16(u"AB\nאב\n12\nاب\n");

    // Stopping inside the first paragraph part.
    {
        auto mixed = createText16(u"Aا1بB");
        StopState state = { 2, {} };

        SBTextEnumerateVisualRuns(mixed, 0, 5, stopAfterLimit, &state);
        assert((state.runs == vector<VisualRun>{{0, 1, 0}, {3, 1, 1}}));

        SBTextRelease(mixed);
    }

    // Stopping on the first run of a later paragraph part.
    {
        StopState state = { 2, {} };

        SBTextEnumerateVisualRuns(text, 4, 6, stopAfterLimit, &state);
        assert((state.runs == vector<VisualRun>{{9, 1, 1}, {6, 3, 0}}));
    }

    // Stopping immediately.
    {
        StopState state = { 1, {} };

        SBTextEnumerateVisualRuns(text, 0, 12, stopAfterLimit, &state);
        assert((state.runs == vector<VisualRun>{{0, 3, 0}}));
    }

    // Never stopping visits every run.
    {
        StopState state = { 100, {} };

        SBTextEnumerateVisualRuns(text, 0, 12, stopAfterLimit, &state);
        assert(state.runs.size() == 4);
    }

    SBTextRelease(text);
}

void TextRunTests::testVisualRunsWithQueries() {
    // Splitting each visual run into shaping runs from inside the function.
    struct ShapingState {
        SBTextRef text;
        const SBAttributeFilter *filter;
        SBAttributeListRef attributes;
        vector<UniformRun> pieces;
    };

    const char16_t codeUnits[] = {
        u'H', u'e', u'l', u'l', u'o', u' ',
        0x05E9, 0x05DC, 0x05D5, 0x05DD,
        u' ', u'w', u'o', u'r', u'l', u'd'
    };
    auto text = createText16(u16string(codeUnits, 16), SBLevelDefaultLTR, true);
    auto registry = SBTextGetAttributeRegistry(text);
    auto typeface = SBAttributeRegistryGetAttributeID(registry, AttributeName::Typeface);

    SBTextSetAttribute(text, 0, 8, typeface, &Typeface::Serif);
    SBTextSetAttribute(text, 8, 8, typeface, &Typeface::SansSerif);

    SBAttributeFilter filter = { typeface, SBAttributeGroupNone, SBAttributeScopeAny };
    ShapingState state = { text, &filter, SBAttributeListCreate(), {} };

    SBTextEnumerateVisualRuns(text, 0, 16, [](const SBRun *run, void *info) -> SBBoolean {
        auto state = static_cast<ShapingState *>(info);
        auto typeface = state->filter->attributeID;
        SBUInteger runEnd = run->offset + run->length;
        SBUInteger index = run->offset;

        while (index < runEnd) {
            SBLevel level;
            SBScript script;
            auto length = SBTextGetRunInfo(state->text, index, runEnd - index,
                SBTextRunBoundaryAll, state->filter, &level, &script, state->attributes);
            auto value = SBAttributeListGetValue(state->attributes, typeface);

            state->pieces.push_back({
                index, length, level, script,
                value ? *static_cast<const AttributeValue *>(value) : 0
            });

            index += length;
        }

        return SBTrue;
    }, &state);

    assert((state.pieces == vector<UniformRun>{
        {0, 6, 0, SBScriptLATN, Typeface::Serif},
        {6, 2, 1, SBScriptHEBR, Typeface::Serif},
        {8, 2, 1, SBScriptHEBR, Typeface::SansSerif},
        {10, 1, 0, SBScriptHEBR, Typeface::SansSerif},
        {11, 5, 0, SBScriptLATN, Typeface::SansSerif}
    }));

    SBAttributeListRelease(state.attributes);
    SBTextRelease(text);
}

#ifdef STANDALONE_TESTING

int main(int argc, const char *argv[]) {
    TextRunTests textRunTests;
    textRunTests.run();

    return 0;
}

#endif
