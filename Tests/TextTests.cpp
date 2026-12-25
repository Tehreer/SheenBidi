/*
 * Copyright (C) 2025-2026 Muhammad Tayyab Akram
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
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <SheenBidi/SBAttributeList.h>
#include <SheenBidi/SBAttributeRegistry.h>
#include <SheenBidi/SBCodepointSequence.h>
#include <SheenBidi/SBText.h>
#include <SheenBidi/SBTextConfig.h>

extern "C" {
#include <API/SBText.h>
#include <Core/List.h>
}

#include "TextTests.h"

using namespace std;
using namespace SheenBidi;

class AttributeRegistryHolder {
public:
    explicit AttributeRegistryHolder(SBAttributeRegistryRef registry)
        : m_ptr(registry) { }

    ~AttributeRegistryHolder() {
        SBAttributeRegistryRelease(m_ptr);
    }

    operator SBAttributeRegistryRef() const { return m_ptr; }

private:
    const SBAttributeRegistryRef m_ptr;
};

class TextConfigHolder {
public:
    explicit TextConfigHolder(SBTextConfigRef config)
        : m_ptr(config) { }

    ~TextConfigHolder() {
        SBTextConfigRelease(m_ptr);
    }

    operator SBTextConfigRef() const { return m_ptr; }

private:
    const SBTextConfigRef m_ptr;
};

struct AttributeName {
    static constexpr auto Color = "color";
    static constexpr auto Alignment = "alignment";
};

struct AttributeID {
    static const SBAttributeID Color;
    static const SBAttributeID Alignment;
};

using AttributeValue = const char *;

struct AttributeItem {
    SBAttributeID attributeID;
    AttributeValue attributeValue;
};

static const auto DefaultAttributeRegistry = [] {
    const vector<SBAttributeInfo> DefaultAttributes = {
        {AttributeName::Color, 1, SBAttributeScopeCharacter},
        {AttributeName::Alignment, 2, SBAttributeScopeParagraph}
    };
    auto instance = SBAttributeRegistryCreate(DefaultAttributes.data(), DefaultAttributes.size(),
        sizeof(AttributeValue), nullptr);

    return AttributeRegistryHolder(instance);
}();

static const auto DefaultTextConfig = [] {
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, nullptr, 0);
    return TextConfigHolder(config);
}();

const SBAttributeID AttributeID::Color = SBAttributeRegistryGetAttributeID(
    DefaultAttributeRegistry, AttributeName::Color);
const SBAttributeID AttributeID::Alignment = SBAttributeRegistryGetAttributeID(
    DefaultAttributeRegistry, AttributeName::Alignment);

/* ==========================================================================
 * Paragraph userInfo test double
 *
 * A minimal refcounted value with a unique tag, used to verify: the provider is consulted exactly
 * for invalidated paragraphs, distinct paragraphs get distinct values, untouched paragraphs keep
 * their identity, and retain/release balance exactly (no leak, no double release). Each test below
 * owns its own local ProviderState and its own local retain/release/provider lambdas rather than
 * sharing any file-scope mutable state; `UserInfoValue::state` is a back-reference to that test's
 * local counters, so a value can update them when it is freed.
 * ========================================================================== */

struct ProviderState;

struct UserInfoValue {
    int refcount;
    int tag;
    ProviderState *state;
};

struct ProviderState {
    int tagCounter = 0;
    int liveCount = 0;
    int callCount = 0;
};

static void verifyParagraphRanges(SBTextRef text, const vector<pair<size_t, size_t>> &ranges) {
    assert(text->analysis.paragraphs.count == ranges.size());

    for (size_t i = 0; i < text->analysis.paragraphs.count; ++i) {
        auto paragraph = ListGetRef(&text->analysis.paragraphs, i);
        auto &range = ranges.at(i);

        assert(paragraph->index == range.first);
        assert(paragraph->length == range.second);
    }
}

struct AttributeRun {
    SBUInteger index;
    SBUInteger length;
    map<SBAttributeID, AttributeValue> attributes;
};

static void verifyAttributeRuns(SBTextRef text, const SBAttributeFilter *filter,
    const vector<AttributeRun> &runs) {
    auto textLength = SBTextGetCodeUnitCount(text);
    auto runList = SBAttributeListCreate();
    auto pointList = SBAttributeListCreate();
    SBUInteger index = 0;
    size_t runIndex = 0;

    assert(runList != nullptr && pointList != nullptr);

    while (index < textLength) {
        // The same list is refilled for every run.
        auto length = SBTextGetRunInfo(text, index, textLength - index,
            SBTextRunBoundaryAttribute, filter, nullptr, nullptr, runList);
        auto itemCount = SBAttributeListGetCount(runList);
        assert(length > 0);

        // The attributes at the start of the run agree, over a stored range inside the run.
        SBUInteger rangeOffset = SBInvalidIndex;
        SBUInteger rangeLength = 0;
        SBTextGetEffectiveAttributes(text, index, filter, pointList,
            &rangeOffset, &rangeLength);
        assert(SBAttributeListGetCount(pointList) == itemCount);
        assert(rangeOffset == index);
        assert(rangeLength > 0 && rangeLength <= length);

        if (itemCount > 0) {
            auto &run = runs.at(runIndex);
            map<SBAttributeID, AttributeValue> attributes;

            for (SBUInteger attrIndex = 0; attrIndex < itemCount; attrIndex++) {
                auto item = reinterpret_cast<const AttributeItem *>(
                    SBAttributeListGetItem(runList, attrIndex));
                attributes[item->attributeID] = item->attributeValue;

                // The value lookup agrees with the item, and with the other getters.
                auto value = SBAttributeListGetValue(runList, item->attributeID);
                assert(value != nullptr);
                assert(*static_cast<const AttributeValue *>(value) == item->attributeValue);

                auto pointValue = SBAttributeListGetValue(pointList, item->attributeID);
                assert(pointValue != nullptr);
                assert(*static_cast<const AttributeValue *>(pointValue) == item->attributeValue);

                SBUInteger valueOffset = SBInvalidIndex;
                SBUInteger valueLength = 0;
                auto textValue = SBTextGetAttributeAtIndex(text, index, item->attributeID,
                    &valueOffset, &valueLength);
                assert(textValue != nullptr);
                assert(*static_cast<const AttributeValue *>(textValue) == item->attributeValue);
                assert(valueOffset == rangeOffset && valueLength == rangeLength);
            }

            assert(index == run.index);
            assert(length == run.length);
            assert(attributes == run.attributes);

            runIndex += 1;
        }

        index += length;
    }

    assert(runIndex == runs.size());

    SBAttributeListRelease(pointList);
    SBAttributeListRelease(runList);
}

static void verifyAttributeRuns(SBTextRef text, SBAttributeScope scope,
    const vector<AttributeRun> &runs) {
    SBAttributeFilter filter = { SBAttributeIDNone, SBAttributeGroupNone, scope };
    verifyAttributeRuns(text, &filter, runs);
}

/* Checks the runs of the attributes that apply over a text, set or default. */
static void verifyEffectiveRuns(SBTextRef text, const SBAttributeFilter *filter,
    const vector<AttributeRun> &runs) {
    auto textLength = SBTextGetCodeUnitCount(text);
    auto list = SBAttributeListCreate();
    SBUInteger index = 0;
    size_t runIndex = 0;

    while (index < textLength) {
        auto length = SBTextGetRunInfo(text, index, textLength - index,
            SBTextRunBoundaryAttribute, filter, nullptr, nullptr, list);
        map<SBAttributeID, AttributeValue> attributes;

        for (SBUInteger i = 0; i < SBAttributeListGetCount(list); i++) {
            auto item = reinterpret_cast<const AttributeItem *>(SBAttributeListGetItem(list, i));
            attributes[item->attributeID] = item->attributeValue;
        }

        auto &run = runs.at(runIndex);
        assert(index == run.index);
        assert(length == run.length);
        assert(attributes == run.attributes);

        index += length;
        runIndex += 1;
    }

    assert(runIndex == runs.size());

    SBAttributeListRelease(list);
}

/* Checks the equality of two texts in both orders. */
static void verifyEquality(SBTextRef first, SBTextRef second, bool isEqual) {
    assert((SBTextIsEqual(first, second) == SBTrue) == isEqual);
    assert((SBTextIsEqual(second, first) == SBTrue) == isEqual);
}

void TextTests::run() {
    testCreateImmutableText();
    testCreateEmptyMutableText();
    testCreateCopyWithDifferentEncodings();
    testCreateImmutableCopy();
    testCreateMutableCopy();
    testGetCodeUnits();
    testAppendCodeUnits();
    testInsertCodeUnits();
    testDeleteCodeUnits();
    testReplaceCodeUnits();
    testSetCodeUnits();
    testGetBidiTypes();
    testGetScripts();
    testGetResolvedLevels();
    testGetParagraphInfo();
    testCodeUnitAccessors();
    testEditingSession();
    testEdgeCases();
    testInvalidOperations();
    testReferenceCounting();
    testDifferentBaseLevels();
    testComplexBidirectionalText();
    testParagraphScenarios();
    testSetAttribute();
    testRemoveAttribute();
    testAttributeEdgeCases();
    testAttributeComplexScenarios();
    testAttributeAnyFilter();
    testAttributeListReuse();
    testAttributeRegistry();
    testParagraphAttributesAfterBoundaryEdit();
    testAttributesOfEmptiedText();
    testAttributeValueRetention();
    testParagraphUserInfoProvider();
    testParagraphUserInfoInvalidation();
    testParagraphUserInfoCopySharing();
    testParagraphUserInfoProviderInCopy();
    testParagraphUserInfoLifecycle();
    testEqualityOfContent();
    testEqualityOfDifferences();
    testEqualityOfAttributes();
    testEqualityValueProtocol();
    testEqualityState();
    testDefaultAttributeRuns();
    testDefaultParagraphAttributes();
    testDefaultAttributeConfig();
    testDefaultAttributeValues();
}

void TextTests::testCreateImmutableText() {
    auto content = "Hello World";
    auto text = SBTextCreate(content, 11, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    assert(SBTextGetEncoding(text) == SBStringEncodingUTF8);
    assert(SBTextGetCodeUnitCount(text) == 11);
    assert(SBTextGetAttributeRegistry(text) == DefaultAttributeRegistry);

    SBTextRelease(text);
}

void TextTests::testCreateEmptyMutableText() {
    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    assert(SBTextGetEncoding(text) == SBStringEncodingUTF8);
    assert(SBTextGetCodeUnitCount(text) == 0);
    assert(SBTextGetAttributeRegistry(text) == DefaultAttributeRegistry);

    SBTextRelease(text);
}

void TextTests::testCreateCopyWithDifferentEncodings() {
    // Test UTF-8
    auto text8 = SBTextCreate("Test UTF-8", 10, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text8 != nullptr);

    // Test UTF-16
    auto text16 = SBTextCreate(u"Hello", 5, SBStringEncodingUTF16, DefaultTextConfig);
    assert(text16 != nullptr);

    // Test UTF-32
    auto text32 = SBTextCreate(U"Hello", 5, SBStringEncodingUTF32, DefaultTextConfig);
    assert(text32 != nullptr);

    assert(SBTextGetEncoding(text8) == SBStringEncodingUTF8);
    assert(SBTextGetEncoding(text16) == SBStringEncodingUTF16);
    assert(SBTextGetEncoding(text32) == SBStringEncodingUTF32);

    SBTextRelease(text8);
    SBTextRelease(text16);
    SBTextRelease(text32);
}

void TextTests::testCreateImmutableCopy() {
    auto content = "Original Text";
    auto original = SBTextCreate(content, 13, SBStringEncodingUTF8, DefaultTextConfig);
    assert(original != nullptr);

    auto copy = SBTextCreateCopy(original);
    assert(copy != nullptr);

    assert(SBTextGetCodeUnitCount(copy) == SBTextGetCodeUnitCount(original));
    assert(SBTextGetEncoding(copy) == SBTextGetEncoding(original));

    // Verify content is the same
    char buffer1[14], buffer2[14];
    SBTextGetCodeUnits(original, 0, 13, buffer1);
    SBTextGetCodeUnits(copy, 0, 13, buffer2);
    assert(memcmp(buffer1, buffer2, 13) == 0);

    SBTextRelease(original);
    SBTextRelease(copy);
}

void TextTests::testCreateMutableCopy() {
    auto content = "Original Text";
    auto original = SBTextCreate(content, 13, SBStringEncodingUTF8, DefaultTextConfig);
    assert(original != nullptr);

    auto mutableCopy = SBTextCreateMutableCopy(original);
    assert(mutableCopy != nullptr);

    assert(SBTextGetCodeUnitCount(mutableCopy) == SBTextGetCodeUnitCount(original));

    // Test that mutable copy can be modified
    auto appendText = " Appended";
    SBTextAppendCodeUnits(mutableCopy, appendText, 9);
    assert(SBTextGetCodeUnitCount(mutableCopy) == 22);

    SBTextRelease(original);
    SBTextRelease(mutableCopy);
}

void TextTests::testGetCodeUnits() {
    const auto content = "Hello World";
    auto text = SBTextCreate(content, 11, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    char buffer[12];
    SBTextGetCodeUnits(text, 0, 11, buffer);
    buffer[11] = '\0';
    assert(strcmp(buffer, "Hello World") == 0);

    // Test partial range
    char partial[6];
    SBTextGetCodeUnits(text, 6, 5, partial);
    partial[5] = '\0';
    assert(strcmp(partial, "World") == 0);

    SBTextRelease(text);
}

void TextTests::testAppendCodeUnits() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    auto content1 = "Hello";
    auto content2 = " World";

    SBTextAppendCodeUnits(text, content1, 5);
    assert(SBTextGetCodeUnitCount(text) == 5);

    SBTextAppendCodeUnits(text, content2, 6);
    assert(SBTextGetCodeUnitCount(text) == 11);

    char buffer[12];
    SBTextGetCodeUnits(text, 0, 11, buffer);
    buffer[11] = '\0';
    assert(strcmp(buffer, "Hello World") == 0);

    SBTextRelease(text);
}

void TextTests::testInsertCodeUnits() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    auto initial = "Hello";
    SBTextAppendCodeUnits(text, initial, 5);

    // Insert in middle
    auto insert = " W";
    SBTextInsertCodeUnits(text, 1, insert, 2);

    char buffer[8];
    SBTextGetCodeUnits(text, 0, 7, buffer);
    buffer[7] = '\0';
    assert(strcmp(buffer, "H Wello") == 0);

    // Insert at beginning
    auto prefix = "Pre";
    SBTextInsertCodeUnits(text, 0, prefix, 3);

    // Insert at end
    auto suffix = " suffix";
    SBTextInsertCodeUnits(text, SBTextGetCodeUnitCount(text), suffix, 7);

    SBTextRelease(text);
}

void TextTests::testDeleteCodeUnits() {
    SBMutableTextRef text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    auto initial = "Hello World";
    SBTextAppendCodeUnits(text, initial, 11);

    // Delete from middle
    SBTextDeleteCodeUnits(text, 5, 6); // Delete " World"
    assert(SBTextGetCodeUnitCount(text) == 5);

    char buffer[6];
    SBTextGetCodeUnits(text, 0, 5, buffer);
    buffer[5] = '\0';
    assert(strcmp(buffer, "Hello") == 0);

    // Delete from beginning
    SBTextDeleteCodeUnits(text, 0, 1); // Delete "H"
    assert(SBTextGetCodeUnitCount(text) == 4);

    // Delete from end
    SBTextDeleteCodeUnits(text, 3, 1); // Delete "o"
    assert(SBTextGetCodeUnitCount(text) == 3);

    SBTextRelease(text);
}

void TextTests::testReplaceCodeUnits() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    auto initial = "Hello World";
    SBTextAppendCodeUnits(text, initial, 11);

    // Replace middle section
    auto replacement = "There";
    SBTextReplaceCodeUnits(text, 6, 5, replacement, 5);

    char buffer[12];
    SBTextGetCodeUnits(text, 0, 11, buffer);
    buffer[11] = '\0';
    assert(strcmp(buffer, "Hello There") == 0);

    // Replace entire content
    auto newContent = "New Text";
    SBTextReplaceCodeUnits(text, 0, 11, newContent, 8);
    assert(SBTextGetCodeUnitCount(text) == 8);

    SBTextRelease(text);
}

void TextTests::testSetCodeUnits() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    auto initial = "Initial Text";
    SBTextAppendCodeUnits(text, initial, 12);

    auto newText = "New Text";
    SBTextSetCodeUnits(text, newText, 8);

    assert(SBTextGetCodeUnitCount(text) == 8);

    char buffer[9];
    SBTextGetCodeUnits(text, 0, 8, buffer);
    buffer[8] = '\0';
    assert(strcmp(buffer, "New Text") == 0);

    SBTextRelease(text);
}

void TextTests::testGetBidiTypes() {
    // Test with mixed-direction text
    auto mixedText = "Hello العالم";
    auto text = SBTextCreate(mixedText, 18, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    SBBidiType types[18];
    SBTextGetBidiTypes(text, 0, 18, types);

    SBBidiType result[] = {
        SBBidiTypeL, SBBidiTypeL, SBBidiTypeL, SBBidiTypeL, SBBidiTypeL, SBBidiTypeWS,
        SBBidiTypeAL, SBBidiTypeBN, SBBidiTypeAL, SBBidiTypeBN, SBBidiTypeAL, SBBidiTypeBN,
        SBBidiTypeAL, SBBidiTypeBN, SBBidiTypeAL, SBBidiTypeBN, SBBidiTypeAL, SBBidiTypeBN
    };
    assert(memcmp(types, result, sizeof(types)) == 0);

    SBTextRelease(text);
}

void TextTests::testGetScripts() {
    auto multiScriptText = "Hello 世界";
    auto text = SBTextCreate(multiScriptText, 12, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    SBScript scripts[12];
    SBTextGetScripts(text, 0, 12, scripts);

    SBScript result[] = {
        SBScriptLATN, SBScriptLATN, SBScriptLATN, SBScriptLATN, SBScriptLATN, SBScriptLATN,
        SBScriptHANI, SBScriptHANI, SBScriptHANI, SBScriptHANI, SBScriptHANI, SBScriptHANI
    };
    assert(memcmp(scripts, result, sizeof(scripts)) == 0);

    SBTextRelease(text);
}

void TextTests::testGetResolvedLevels() {
    auto rtlText = "مرحبا";
    auto text = SBTextCreate(rtlText, 10, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    SBLevel levels[10];
    SBTextGetResolvedLevels(text, 0, 10, levels);

    SBLevel result[] = {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1
    };
    assert(memcmp(levels, result, sizeof(levels)) == 0);

    SBTextRelease(text);
}

void TextTests::testGetParagraphInfo() {
    auto content = "First paragraph.\nSecond paragraph.";
    auto text = SBTextCreate(content, 34, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    SBParagraphInfo info;

    // Test the first paragraph
    SBTextGetParagraphInfo(text, 0, &info);
    assert(info.offset == 0);
    assert(info.length == 17);
    assert(info.baseLevel == 0);

    // Test the second paragraph
    SBTextGetParagraphInfo(text, 17, &info);
    assert(info.offset == 17);
    assert(info.length == 17);
    assert(info.baseLevel == 0);

    SBTextRelease(text);
}

void TextTests::testCodeUnitAccessors() {
    // UTF-8: pointer, range copy and single code unit agree.
    {
        auto content = "Hello\nWorld";
        auto text = SBTextCreate(content, 11, SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto codeUnits = static_cast<const SBUInt8 *>(SBTextGetCodeUnitsPtr(text));
        auto bidiTypes = SBTextGetBidiTypesPtr(text);
        assert(memcmp(codeUnits, content, 11) == 0);

        for (SBUInteger i = 0; i < 11; i++) {
            assert(SBTextGetCodeUnitAtIndex(text, i) == static_cast<SBUInt8>(content[i]));
            assert(SBTextGetBidiTypeAtIndex(text, i) == bidiTypes[i]);
        }

        assert(SBTextGetBidiTypeAtIndex(text, 0) == SBBidiTypeL);
        assert(SBTextGetBidiTypeAtIndex(text, 5) == SBBidiTypeB);

        SBTextRelease(text);
    }

    // UTF-16 and UTF-32 code units are widened to 32 bits.
    {
        auto text16 = SBTextCreate(u"Aא", 2, SBStringEncodingUTF16, DefaultTextConfig);
        assert(SBTextGetCodeUnitAtIndex(text16, 0) == 0x41);
        assert(SBTextGetCodeUnitAtIndex(text16, 1) == 0x05D0);
        assert(SBTextGetBidiTypeAtIndex(text16, 1) == SBBidiTypeR);
        SBTextRelease(text16);

        auto text32 = SBTextCreate(U"\U0001F600", 1, SBStringEncodingUTF32, DefaultTextConfig);
        assert(SBTextGetCodeUnitAtIndex(text32, 0) == 0x1F600);
        SBTextRelease(text32);
    }

    // Code units and bidi types are up to date inside a batch of edits.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextBeginEditing(text);
        SBTextAppendCodeUnits(text, "abc", 3);
        SBTextInsertCodeUnits(text, 1, "\n", 1);

        assert(SBTextGetCodeUnitCount(text) == 4);
        assert(SBTextGetCodeUnitAtIndex(text, 1) == '\n');
        assert(SBTextGetBidiTypeAtIndex(text, 1) == SBBidiTypeB);
        assert(memcmp(SBTextGetCodeUnitsPtr(text), "a\nbc", 4) == 0);
        assert(SBTextGetBidiTypesPtr(text)[2] == SBBidiTypeL);

        SBTextEndEditing(text);
        SBTextRelease(text);
    }

    // A text can be created without a config.
    {
        auto text = SBTextCreate("abc", 3, SBStringEncodingUTF8, nullptr);
        assert(text != nullptr);
        assert(SBTextGetAttributeRegistry(text) == nullptr);

        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.offset == 0);
        assert(info.length == 3);
        assert(info.baseLevel == 0);
        assert(SBTextGetResolvedLevelAtIndex(text, 0) == 0);
        assert(SBTextGetAttributeAtIndex(text, 0, AttributeID::Color, nullptr, nullptr) == nullptr);

        auto list = SBAttributeListCreate();
        SBUInteger rangeOffset = SBInvalidIndex;
        SBUInteger rangeLength = 0;

        // Without a registry, the list stays empty over the whole text.
        SBTextGetEffectiveAttributes(text, 1, nullptr, list, &rangeOffset, &rangeLength);
        assert(SBAttributeListGetCount(list) == 0);
        assert(rangeOffset == 0 && rangeLength == 3);
        assert(SBTextGetRunInfo(text, 0, 3, SBTextRunBoundaryAll, nullptr,
            nullptr, nullptr, list) == 3);
        assert(SBAttributeListGetCount(list) == 0);

        SBAttributeListRelease(list);
        SBTextRelease(text);
    }
}

void TextTests::testEditingSession() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    SBTextBeginEditing(text);

    // Perform multiple operations without analysis
    auto text1 = "First";
    auto text2 = "Second";
    auto text3 = "Third";

    SBTextAppendCodeUnits(text, text1, 5);
    SBTextAppendCodeUnits(text, text2, 6);
    SBTextInsertCodeUnits(text, 5, text3, 5);

    // End editing - analysis should happen now
    SBTextEndEditing(text);

    assert(SBTextGetCodeUnitCount(text) == 16);

    SBTextRelease(text);
}

void TextTests::testEdgeCases() {
    // Test empty text
    auto emptyText = SBTextCreate("", 0, SBStringEncodingUTF8, DefaultTextConfig);
    assert(emptyText != nullptr);
    assert(SBTextGetCodeUnitCount(emptyText) == 0);
    SBTextRelease(emptyText);

    // Test very long text
    string content(1000, 'A');
    auto longText = SBTextCreate(content.c_str(), 1000, SBStringEncodingUTF8, DefaultTextConfig);
    assert(longText != nullptr);
    assert(SBTextGetCodeUnitCount(longText) == 1000);
    SBTextRelease(longText);
}

void TextTests::testInvalidOperations() {
    auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    // Test operations on empty text
    SBTextAppendCodeUnits(text, nullptr, 0);
    SBTextInsertCodeUnits(text, 0, nullptr, 0);
    SBTextDeleteCodeUnits(text, 0, 0);
    SBTextSetCodeUnits(text, nullptr, 0);
    SBTextReplaceCodeUnits(text, 0, 0, nullptr, 0);

    SBTextRelease(text);
}

void TextTests::testReferenceCounting() {
    auto testText = "Reference counting test";
    auto text = SBTextCreate(testText, 23, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    // Test retain/release
    auto retained = SBTextRetain(text);
    assert(retained == text);

    SBTextRelease(retained);
    SBTextRelease(text);
}

void TextTests::testDifferentBaseLevels() {
    auto rtlConfig = SBTextConfigCreate();
    SBTextConfigSetBaseLevel(rtlConfig, 1);

    auto testText = "Test text";
    auto text = SBTextCreate(testText, 9, SBStringEncodingUTF8, rtlConfig);
    assert(text != nullptr);

    // Verify text was created successfully regardless of base level
    assert(SBTextGetCodeUnitCount(text) == 9);

    SBTextRelease(text);
    SBTextConfigRelease(rtlConfig);
}

void TextTests::testComplexBidirectionalText() {
    // Mixed LTR/RTL text
    auto complexText = "Hello (שלום) World";
    auto text = SBTextCreate(complexText, 22, SBStringEncodingUTF8, DefaultTextConfig);
    assert(text != nullptr);

    // Test all getter functions on complex text
    char codeUnits[22];
    SBTextGetCodeUnits(text, 0, 22, codeUnits);

    SBBidiType bidiTypes[22];
    SBTextGetBidiTypes(text, 0, 22, bidiTypes);

    SBScript scripts[22];
    SBTextGetScripts(text, 0, 22, scripts);

    SBLevel levels[22];
    SBTextGetResolvedLevels(text, 0, 22, levels);

    // Verify we can process complex text without crashes
    assert(SBTextGetCodeUnitCount(text) == 22);

    SBTextRelease(text);
}

void TextTests::testParagraphScenarios() {
    // Basic single paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Single paragraph text";
        SBTextAppendCodeUnits(text, content, 21);

        verifyParagraphRanges(text, {{0, 21}});

        SBTextRelease(text);
    }

    // Multiple paragraphs with \n separator
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First paragraph\nSecond paragraph\nThird paragraph";
        SBTextAppendCodeUnits(text, content, 48);

        verifyParagraphRanges(text, {{0, 16}, {16, 17}, {33, 15}});

        SBTextRelease(text);
    }

    // Multiple paragraphs with \r\n separator (Windows-style)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First paragraph\r\nSecond paragraph\r\nThird paragraph";
        SBTextAppendCodeUnits(text, content, 50);

        verifyParagraphRanges(text, {{0, 17}, {17, 18}, {35, 15}});

        SBTextRelease(text);
    }

    // Mixed line endings: \n, \r\n, and \r
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Unix line\nWindows line\r\nOld Mac line\rEnd";
        SBTextAppendCodeUnits(text, content, 40);

        verifyParagraphRanges(text, {{0, 10}, {10, 14}, {24, 13}, {37, 3}});

        SBTextRelease(text);
    }

    // Empty paragraphs (consecutive line breaks)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\n\nThird\n\n\nSixth";
        SBTextAppendCodeUnits(text, content, 20);

        verifyParagraphRanges(text, {{0, 6}, {6, 1}, {7, 6}, {13, 1}, {14, 1}, {15, 5}});

        SBTextRelease(text);
    }

    // Paragraph starting with line break
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "\nStarts with newline";
        SBTextAppendCodeUnits(text, content, 20);

        verifyParagraphRanges(text, {{0, 1}, {1, 19}});

        SBTextRelease(text);
    }

    // Paragraph ending with line break
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Ends with newline\n";
        SBTextAppendCodeUnits(text, content, 18);

        verifyParagraphRanges(text, {{0, 18}});

        SBTextRelease(text);
    }

    // Only line breaks
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "\n\n\n";
        SBTextAppendCodeUnits(text, content, 3);

        verifyParagraphRanges(text, {{0, 1}, {1, 1}, {2, 1}});

        SBTextRelease(text);
    }

    // Insert at start
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Paragraph1\nParagraph2";
        SBTextAppendCodeUnits(text, content, 21);

        SBTextInsertCodeUnits(text, 0, "Start ", 6);

        verifyParagraphRanges(text, {{0, 17}, {17, 10}});

        SBTextRelease(text);
    }

    // Insert within paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello World";
        SBTextAppendCodeUnits(text, content, 11);

        SBTextInsertCodeUnits(text, 5, " My", 3);

        verifyParagraphRanges(text, {{0, 14}});

        SBTextRelease(text);
    }

    // Insert new line splits paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "HelloWorld";
        SBTextAppendCodeUnits(text, content, 10);

        SBTextInsertCodeUnits(text, 5, "\n", 1);

        verifyParagraphRanges(text, {{0, 6}, {6, 5}});

        SBTextRelease(text);
    }

    // Insert \r\n splits paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "HelloWorld";
        SBTextAppendCodeUnits(text, content, 10);

        SBTextInsertCodeUnits(text, 5, "\r\n", 2);

        verifyParagraphRanges(text, {{0, 7}, {7, 5}});

        SBTextRelease(text);
    }

    // Insert at paragraph boundary
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\nSecond";
        SBTextAppendCodeUnits(text, content, 12);

        SBTextInsertCodeUnits(text, 6, "Inserted ", 9);

        verifyParagraphRanges(text, {{0, 6}, {6, 15}});

        SBTextRelease(text);
    }

    // Remove within single paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "HelloWorld";
        SBTextAppendCodeUnits(text, content, 10);

        SBTextDeleteCodeUnits(text, 2, 3);

        verifyParagraphRanges(text, {{0, 7}});

        SBTextRelease(text);
    }

    // Remove paragraph boundary (\n)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Paragraph1\nParagraph2\nParagraph3";
        SBTextAppendCodeUnits(text, content, 32);

        SBTextDeleteCodeUnits(text, 10, 1); // Remove \n

        verifyParagraphRanges(text, {{0, 21}, {21, 10}});

        SBTextRelease(text);
    }

    // Remove paragraph boundary (\r\n)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\r\nSecond\r\nThird";
        SBTextAppendCodeUnits(text, content, 20);

        SBTextDeleteCodeUnits(text, 5, 2); // Remove \r\n

        verifyParagraphRanges(text, {{0, 13}, {13, 5}});

        SBTextRelease(text);
    }

    // Remove only part of \r\n (should still split paragraphs)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\r\nSecond";
        SBTextAppendCodeUnits(text, content, 13);

        SBTextDeleteCodeUnits(text, 5, 1); // Remove \r only

        verifyParagraphRanges(text, {{0, 6}, {6, 6}}); // \n still causes split

        SBTextRelease(text);
    }

    // Remove spanning multiple paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "P1\nP2\nP3\nP4";
        SBTextAppendCodeUnits(text, content, 11);

        SBTextDeleteCodeUnits(text, 2, 5); // Remove "\nP2\n"

        verifyParagraphRanges(text, {{0, 4}, {4, 2}}); // "P1\n" + "P3\nP4"

        SBTextRelease(text);
    }

    // Remove entire paragraph including boundary
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\nSecond\nThird";
        SBTextAppendCodeUnits(text, content, 18);

        SBTextDeleteCodeUnits(text, 0, 7); // Remove "First\n"

        verifyParagraphRanges(text, {{0, 6}, {6, 5}}); // "Second\nThird"

        SBTextRelease(text);
    }

    // Remove all text
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Line1\nLine2";
        SBTextAppendCodeUnits(text, content, 11);

        SBTextDeleteCodeUnits(text, 0, 11);

        verifyParagraphRanges(text, {});

        SBTextRelease(text);
    }

    // Insert into empty text
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextInsertCodeUnits(text, 0, "New", 3);

        verifyParagraphRanges(text, {{0, 3}});

        SBTextRelease(text);
    }

    // Replace across boundary
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "ABC\nDEF";
        SBTextAppendCodeUnits(text, content, 7);

        SBTextReplaceCodeUnits(text, 2, 3, "XY", 2); // Replace "C\nD" with "XY"

        verifyParagraphRanges(text, {{0, 6}}); // "ABXYEF" as single paragraph

        SBTextRelease(text);
    }

    // Replace paragraph boundary with text (merge paragraphs)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\nSecond";
        SBTextAppendCodeUnits(text, content, 12);

        SBTextReplaceCodeUnits(text, 5, 1, " and ", 5); // Replace \n with " and "

        verifyParagraphRanges(text, {{0, 16}}); // "First and Second" as single paragraph

        SBTextRelease(text);
    }

    // Replace text with paragraph boundary (split paragraph)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello World";
        SBTextAppendCodeUnits(text, content, 11);

        SBTextReplaceCodeUnits(text, 5, 1, "\n", 1); // Replace space with \n

        verifyParagraphRanges(text, {{0, 6}, {6, 5}}); // "Hello\nWorld"

        SBTextRelease(text);
    }

    // Complex replacement spanning multiple paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "P1\nP2\nP3\nP4";
        SBTextAppendCodeUnits(text, content, 11);

        SBTextReplaceCodeUnits(text, 2, 5, "Middle\r\nText", 12); // Replace "\nP2\n" with "Middle\r\nText"

        verifyParagraphRanges(text, {{0, 10}, {10, 6}, {16, 2}}); // "P1Middle\r\nTextP3\nP4"

        SBTextRelease(text);
    }

    // Append to text with existing paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First\nSecond";
        SBTextAppendCodeUnits(text, content, 12);

        SBTextAppendCodeUnits(text, "\nThird", 6);

        verifyParagraphRanges(text, {{0, 6}, {6, 7}, {13, 5}});

        SBTextRelease(text);
    }

    // Append empty string
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Existing";
        SBTextAppendCodeUnits(text, content, 8);

        SBTextAppendCodeUnits(text, "", 0);

        verifyParagraphRanges(text, {{0, 8}});

        SBTextRelease(text);
    }

    // Set code units on existing text (complete replacement)
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Old text\nwith paragraphs";
        SBTextAppendCodeUnits(text, content, 24);

        auto newContent = "New single paragraph";
        SBTextSetCodeUnits(text, newContent, 20);

        verifyParagraphRanges(text, {{0, 20}});

        SBTextRelease(text);
    }

    // Unicode paragraph separators
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        // U+2029 is PARAGRAPH SEPARATOR
        auto content = "First\xE2\x80\xA9Second\xE2\x80\xA9Third";
        SBTextAppendCodeUnits(text, content, 22);

        verifyParagraphRanges(text, {{0, 8}, {8, 9}, {17, 5}});

        SBTextRelease(text);
    }

    // Mixed Unicode and ASCII paragraph separators
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        // Mix of \n, \r\n, and U+2029
        auto content = "Line1\nLine2\r\nLine3\xE2\x80\xA9Line4";
        SBTextAppendCodeUnits(text, content, 26);

        verifyParagraphRanges(text, {{0, 6}, {6, 7}, {13, 8}, {21, 5}});

        SBTextRelease(text);
    }

    // Very long paragraph
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        string longParagraph(1000, 'A'); // 1000 'A's
        SBTextAppendCodeUnits(text, longParagraph.c_str(), 1000);

        verifyParagraphRanges(text, {{0, 1000}});

        SBTextRelease(text);
    }

    // Many small paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        string manyParagraphs;
        for (int i = 0; i < 50; ++i) {
            manyParagraphs += "P" + to_string(i) + "\n";
        }
        SBTextAppendCodeUnits(text, manyParagraphs.c_str(), manyParagraphs.length());

        // Should have 50 paragraphs
        assert(text->analysis.paragraphs.count == 50);

        SBTextRelease(text);
    }

    // Editing session with paragraph modifications
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextBeginEditing(text);

        auto content = "Initial\nText";
        SBTextAppendCodeUnits(text, content, 12);

        SBTextInsertCodeUnits(text, 7, "\nInserted", 9); // After "Initial"
        SBTextDeleteCodeUnits(text, 0, 8); // Remove "Initial\n"
        SBTextReplaceCodeUnits(text, 8, 5, "Modified", 8); // Replace "Text"

        SBTextEndEditing(text);

        verifyParagraphRanges(text, {{0, 16}}); // "InsertedModified"

        SBTextRelease(text);
    }

    // RTL text paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello (مرحبا)\nWorld (عالم)";
        SBTextAppendCodeUnits(text, content, 35);

        verifyParagraphRanges(text, {{0, 19}, {19, 16}});

        SBTextRelease(text);
    }

    // Empty text then add content
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        verifyParagraphRanges(text, {});

        SBTextAppendCodeUnits(text, "First\nSecond", 12);

        verifyParagraphRanges(text, {{0, 6}, {6, 6}});

        SBTextRelease(text);
    }

    // Multiple operations in sequence
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "Start", 5);
        verifyParagraphRanges(text, {{0, 5}});

        SBTextInsertCodeUnits(text, 2, "\n", 1);
        verifyParagraphRanges(text, {{0, 3}, {3, 3}});

        SBTextAppendCodeUnits(text, "\nEnd", 4);
        verifyParagraphRanges(text, {{0, 3}, {3, 4}, {7, 3}});

        SBTextDeleteCodeUnits(text, 3, 2);
        verifyParagraphRanges(text, {{0, 3}, {3, 2}, {5, 3}});

        SBTextRelease(text);
    }
}

void TextTests::testSetAttribute() {
    // Test setting character-scoped attribute
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello World";
        SBTextAppendCodeUnits(text, content, 11);

        // Set color attribute on entire text
        AttributeValue redColor("red");
        SBTextSetAttribute(text, 0, 11, AttributeID::Color, &redColor);

        // Set color attribute on partial range
        AttributeValue blueColor("blue");
        SBTextSetAttribute(text, 0, 5, AttributeID::Color, &blueColor);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 5, {{AttributeID::Color, blueColor}}},
            {5, 6, {{AttributeID::Color, redColor}}}
        });

        SBTextRelease(text);
    }

    // Test setting paragraph-scoped attribute
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First paragraph.\nSecond paragraph.";
        SBTextAppendCodeUnits(text, content, 34);

        // Set alignment attribute on first paragraph
        AttributeValue centerAlign("center");
        SBTextSetAttribute(text, 0, 17, AttributeID::Alignment, &centerAlign);

        // Set alignment attribute on second paragraph
        AttributeValue rightAlign("right");
        SBTextSetAttribute(text, 17, 17, AttributeID::Alignment, &rightAlign);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 17, {{AttributeID::Alignment, centerAlign}}},
            {17, 17, {{AttributeID::Alignment, rightAlign}}}
        });

        SBTextRelease(text);
    }

    // Test setting attribute on empty text
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        // Should handle zero-length range gracefully
        AttributeValue colorValue("test");
        SBTextSetAttribute(text, 0, 0, AttributeID::Color, &colorValue);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {});

        SBTextRelease(text);
    }

    // Test setting multiple attributes on the same range
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Test content";
        SBTextAppendCodeUnits(text, content, 12);

        AttributeValue colorValue("green");
        AttributeValue alignValue("left");

        // Set multiple attributes on same range
        SBTextSetAttribute(text, 0, 12, AttributeID::Color, &colorValue);
        SBTextSetAttribute(text, 0, 12, AttributeID::Alignment, &alignValue);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 12, {{AttributeID::Color, colorValue}}}
        });
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 12, {{AttributeID::Alignment, alignValue}}}
        });

        SBTextRelease(text);
    }

    // Test setting attribute with editing session
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextBeginEditing(text);

        auto content = "Editing session test";
        SBTextAppendCodeUnits(text, content, 20);

        // Set attribute during editing session
        AttributeValue colorValue("yellow");
        SBTextSetAttribute(text, 0, 20, AttributeID::Color, &colorValue);

        SBTextEndEditing(text);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 20, {{AttributeID::Color, colorValue}}}
        });

        SBTextRelease(text);
    }
}

void TextTests::testRemoveAttribute() {
    // Test removing character-scoped attribute
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello World";
        SBTextAppendCodeUnits(text, content, 11);

        // Set color attribute first
        AttributeValue redColor("red");
        SBTextSetAttribute(text, 0, 11, AttributeID::Color, &redColor);

        // Remove color attribute from entire text
        SBTextRemoveAttribute(text, 0, 11, AttributeID::Color);

        // Remove again (should be idempotent)
        SBTextRemoveAttribute(text, 0, 11, AttributeID::Color);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {});

        SBTextRelease(text);
    }

    // Test removing paragraph-scoped attribute
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First paragraph.\nSecond paragraph.";
        SBTextAppendCodeUnits(text, content, 34);

        // Set alignment attribute on both paragraphs
        AttributeValue centerAlign("center");
        SBTextSetAttribute(text, 0, 34, AttributeID::Alignment, &centerAlign);

        // Remove alignment from the first paragraph only
        SBTextRemoveAttribute(text, 0, 17, AttributeID::Alignment);

        // Alignment should still exist on the second paragraph
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {17, 17, {{AttributeID::Alignment, centerAlign}}}
        });

        SBTextRelease(text);
    }

    // Test removing paragraph-scoped attribute from partially covered paragraphs
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "First paragraph.\nSecond paragraph.";
        SBTextAppendCodeUnits(text, content, 34);

        AttributeValue centerAlign("center");
        SBTextSetAttribute(text, 0, 34, AttributeID::Alignment, &centerAlign);

        // Neither range covers a whole paragraph, so nothing is removed
        SBTextRemoveAttribute(text, 0, 5, AttributeID::Alignment);
        SBTextRemoveAttribute(text, 5, 15, AttributeID::Alignment);
        SBTextRemoveAttribute(text, 20, 14, AttributeID::Alignment);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 34, {{AttributeID::Alignment, centerAlign}}}
        });

        // Only the fully covered first paragraph loses the attribute
        SBTextRemoveAttribute(text, 0, 20, AttributeID::Alignment);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {17, 17, {{AttributeID::Alignment, centerAlign}}}
        });

        SBTextRelease(text);
    }

    // Test removing attribute from partial range
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello World";
        SBTextAppendCodeUnits(text, content, 11);

        // Set color attribute on entire text
        AttributeValue redColor("red");
        SBTextSetAttribute(text, 0, 11, AttributeID::Color, &redColor);

        // Remove color from first half only
        SBTextRemoveAttribute(text, 0, 5, AttributeID::Color);

        // Color should still exist on second half
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {5, 6, {{AttributeID::Color, redColor}}}
        });

        SBTextRelease(text);
    }

    // Test removing non-existent attribute
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Test content";
        SBTextAppendCodeUnits(text, content, 12);

        // Remove attribute that was never set (should succeed)
        SBTextRemoveAttribute(text, 0, 12, AttributeID::Color);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {});

        SBTextRelease(text);
    }

    // Test removing attribute from empty text
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        // Should handle zero-length range gracefully
        SBTextRemoveAttribute(text, 0, 0, AttributeID::Color);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {});

        SBTextRelease(text);
    }

    // Test removing attribute with editing session
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Editing session test";
        SBTextAppendCodeUnits(text, content, 20);

        // Set attribute first
        AttributeValue colorValue("yellow");
        SBTextSetAttribute(text, 0, 20, AttributeID::Color, &colorValue);

        SBTextBeginEditing(text);

        // Remove attribute during editing session
        SBTextRemoveAttribute(text, 0, 20, AttributeID::Color);

        SBTextEndEditing(text);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {});

        SBTextRelease(text);
    }
}

void TextTests::testAttributeEdgeCases() {
    // Test attribute operations on boundary conditions
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Short";
        SBTextAppendCodeUnits(text, content, 5);

        // Set attribute at very end
        AttributeValue colorValue("red");
        SBTextSetAttribute(text, 4, 1, AttributeID::Color, &colorValue);

        // Remove from single character
        SBTextRemoveAttribute(text, 4, 1, AttributeID::Color);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {});

        SBTextRelease(text);
    }

    // Test attribute operations after text modifications
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Original text";
        SBTextAppendCodeUnits(text, content, 13);

        // Set attribute
        AttributeValue colorValue("blue");
        SBTextSetAttribute(text, 0, 13, AttributeID::Color, &colorValue);

        // Insert text in middle
        auto insertText = " modified";
        SBTextInsertCodeUnits(text, 8, insertText, 9);

        // Attribute should still be present
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 22, {{AttributeID::Color, colorValue}}}
        });

        // Remove part of the text
        SBTextDeleteCodeUnits(text, 0, 8);

        // Attribute should still be present on remaining text
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 14, {{AttributeID::Color, colorValue}}}
        });

        SBTextRelease(text);
    }

    // Test multiple attribute types on overlapping ranges
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Test content for multiple attributes";
        SBTextAppendCodeUnits(text, content, 37);

        // Set color on the first half
        AttributeValue redColor("red");
        SBTextSetAttribute(text, 0, 18, AttributeID::Color, &redColor);

        // Set alignment on overlapping range
        AttributeValue centerAlign("center");
        SBTextSetAttribute(text, 10, 20, AttributeID::Alignment, &centerAlign);

        // Remove color from the middle section
        SBTextRemoveAttribute(text, 5, 10, AttributeID::Color);

        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 5, {{AttributeID::Color, redColor}}},
            {15, 3, {{AttributeID::Color, redColor}}},
        });
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 37, {{AttributeID::Alignment, centerAlign}}}
        });

        SBTextRelease(text);
    }
}

void TextTests::testAttributeComplexScenarios() {
    // Test attributes with complex text modifications
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Start Middle End";
        SBTextAppendCodeUnits(text, content, 16);

        // Set attributes on various ranges
        AttributeValue redColor("red");
        AttributeValue blueColor("blue");
        AttributeValue greenColor("green");

        SBTextSetAttribute(text, 0, 5, AttributeID::Color, &redColor);    // "Start" - red
        SBTextSetAttribute(text, 6, 6, AttributeID::Color, &blueColor);   // "Middle" - blue
        SBTextSetAttribute(text, 13, 3, AttributeID::Color, &greenColor); // "End" - green

        // Insert text that splits an attributed range
        auto insertText = "New";
        SBTextInsertCodeUnits(text, 6, insertText, 3); // Insert before "Middle"

        // "Middle" should still be blue, but now at different position
        // "New" should have no color attribute
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 5, {{AttributeID::Color, redColor}}},
            {9, 6, {{AttributeID::Color, blueColor}}},
            {16, 3, {{AttributeID::Color, greenColor}}}
        });

        // Delete text that contains attributes
        SBTextDeleteCodeUnits(text, 0, 4); // Delete "Star" from "Start"

        // Remaining "t" should still be red
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 1, {{AttributeID::Color, redColor}}},
            {5, 6, {{AttributeID::Color, blueColor}}},
            {12, 3, {{AttributeID::Color, greenColor}}}
        });

        // Replace text with attributes
        auto replaceText = "Replacement";
        SBTextReplaceCodeUnits(text, 5, 6, replaceText, 11); // Replace "Middle"

        // Replacement text should inherit blue color
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {0, 1, {{AttributeID::Color, redColor}}},
            {5, 11, {{AttributeID::Color, blueColor}}},
            {17, 3, {{AttributeID::Color, greenColor}}}
        });

        SBTextRelease(text);
    }

    // Test attributes with bidirectional text
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "Hello (العربية) World";
        SBTextAppendCodeUnits(text, content, 25);

        // Set attributes on mixed-direction text
        AttributeValue colorValue("purple");
        SBTextSetAttribute(text, 7, 8, AttributeID::Color, &colorValue); // Arabic text

        // Verify we can iterate attributes on bidirectional text
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {7, 8, {{AttributeID::Color, colorValue}}}
        });

        SBTextRelease(text);
    }

    // Test attribute persistence across copy operations
    {
        auto original = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(original != nullptr);

        auto content = "Text with attributes";
        SBTextAppendCodeUnits(original, content, 20);

        // Set attributes
        AttributeValue colorValue("orange");
        AttributeValue alignValue("justify");

        SBTextSetAttribute(original, 0, 20, AttributeID::Color, &colorValue);
        SBTextSetAttribute(original, 0, 20, AttributeID::Alignment, &alignValue);

        // Create immutable copy
        auto immutableCopy = SBTextCreateCopy(original);
        assert(immutableCopy != nullptr);

        // Create mutable copy
        auto mutableCopy = SBTextCreateMutableCopy(original);
        assert(mutableCopy != nullptr);

        // Verify copies have same content and attributes
        assert(SBTextGetCodeUnitCount(immutableCopy) == SBTextGetCodeUnitCount(original));
        verifyAttributeRuns(immutableCopy, SBAttributeScopeCharacter, {
            {0, 20, {{AttributeID::Color, colorValue}}}
        });
        verifyAttributeRuns(immutableCopy, SBAttributeScopeParagraph, {
            {0, 20, {{AttributeID::Alignment, alignValue}}}
        });

        assert(SBTextGetCodeUnitCount(mutableCopy) == SBTextGetCodeUnitCount(original));
        verifyAttributeRuns(mutableCopy, SBAttributeScopeCharacter, {
            {0, 20, {{AttributeID::Color, colorValue}}}
        });
        verifyAttributeRuns(mutableCopy, SBAttributeScopeParagraph, {
            {0, 20, {{AttributeID::Alignment, alignValue}}}
        });

        SBTextRelease(original);
        SBTextRelease(immutableCopy);
        SBTextRelease(mutableCopy);
    }
}

void TextTests::testAttributeAnyFilter() {
    // Different character-scoped values combined with a uniform paragraph-scoped value spanning
    // the whole text: a NULL filter must split on the character-scope boundary while
    // merging the paragraph-scoped value across it, combining both scopes into each run.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "ABCDEF";
        SBTextAppendCodeUnits(text, content, 6);

        AttributeValue redColor = "red";
        AttributeValue blueColor = "blue";
        AttributeValue leftAlign = "left";

        SBTextSetAttribute(text, 0, 3, AttributeID::Color, &redColor);
        SBTextSetAttribute(text, 3, 3, AttributeID::Color, &blueColor);
        SBTextSetAttribute(text, 0, 6, AttributeID::Alignment, &leftAlign);

        verifyAttributeRuns(text, nullptr, {
            {0, 3, {{AttributeID::Color, redColor}, {AttributeID::Alignment, leftAlign}}},
            {3, 3, {{AttributeID::Color, blueColor}, {AttributeID::Alignment, leftAlign}}}
        });

        SBTextRelease(text);
    }

    // Equal adjacent character-scoped values must merge into a single run under a NULL filter,
    // exactly as under an explicit collection filter.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        auto content = "World";
        SBTextAppendCodeUnits(text, content, 5);

        AttributeValue greenColor = "green";
        SBTextSetAttribute(text, 0, 2, AttributeID::Color, &greenColor);
        SBTextSetAttribute(text, 2, 3, AttributeID::Color, &greenColor);

        verifyAttributeRuns(text, nullptr, {
            {0, 5, {{AttributeID::Color, greenColor}}}
        });

        SBTextRelease(text);
    }
}

struct CountedValue {
    int refcount;
    int liveTotal;
};

using CountedPointer = CountedValue *;

static SBAttributeRegistryRef createCountingRegistry() {
    const vector<SBAttributeInfo> attributes = {
        {"first", 1, SBAttributeScopeCharacter},
        {"second", 1, SBAttributeScopeCharacter}
    };
    SBAttributeValueProtocol protocol = {
        nullptr,
        [](const void *value) -> const void * {
            (*static_cast<const CountedPointer *>(value))->refcount++;
            return value;
        },
        [](const void *value) {
            auto counted = *static_cast<const CountedPointer *>(value);
            assert(counted->refcount > 0);
            counted->refcount--;
        }
    };

    return SBAttributeRegistryCreate(attributes.data(), attributes.size(),
        sizeof(CountedPointer), &protocol);
}

void TextTests::testAttributeListReuse() {
    auto registry = createCountingRegistry();
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, registry, nullptr, 0);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(text, "ABCDEF", 6);

    CountedValue red = { 0, 0 };
    CountedValue blue = { 0, 0 };
    CountedPointer redPointer = &red;
    CountedPointer bluePointer = &blue;

    auto first = SBAttributeRegistryGetAttributeID(registry, "first");
    auto second = SBAttributeRegistryGetAttributeID(registry, "second");

    SBTextSetAttribute(text, 0, 3, first, &redPointer);
    SBTextSetAttribute(text, 3, 3, first, &bluePointer);
    SBTextSetAttribute(text, 0, 6, second, &redPointer);

    auto redHeldByText = red.refcount;
    auto blueHeldByText = blue.refcount;
    assert(redHeldByText > 0 && blueHeldByText > 0);

    auto list = SBAttributeListCreate();
    assert(list != nullptr);
    assert(SBAttributeListGetCount(list) == 0);
    assert(SBAttributeListGetValue(list, first) == nullptr);

    // Clearing an unbound list is harmless.
    SBAttributeListClear(list);

    SBUInteger rangeOffset = SBInvalidIndex;
    SBUInteger rangeLength = 0;

    // Filling retains the copied values, and reports the range of the stored attributes.
    SBTextGetEffectiveAttributes(text, 0, nullptr, list, &rangeOffset, &rangeLength);
    assert(SBAttributeListGetCount(list) == 2);
    assert(rangeOffset == 0 && rangeLength == 3);
    assert(red.refcount == redHeldByText + 2);
    assert(*static_cast<const CountedPointer *>(SBAttributeListGetValue(list, first)) == &red);

    // Refilling releases the previous values before retaining the new ones.
    SBTextGetEffectiveAttributes(text, 3, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 2);
    assert(red.refcount == redHeldByText + 1);
    assert(blue.refcount == blueHeldByText + 1);
    assert(*static_cast<const CountedPointer *>(SBAttributeListGetValue(list, first)) == &blue);

    // An ID filter selects a single attribute.
    SBAttributeFilter idFilter = { second, SBAttributeGroupNone, SBAttributeScopeAny };
    SBTextGetEffectiveAttributes(text, 3, &idFilter, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 1);
    assert(SBAttributeListGetItem(list, 0)->attributeID == second);
    assert(SBAttributeListGetValue(list, first) == nullptr);
    assert(red.refcount == redHeldByText + 1);
    assert(blue.refcount == blueHeldByText);

    // A group filter that matches nothing leaves the list empty.
    SBAttributeFilter groupFilter = { SBAttributeIDNone, 7, SBAttributeScopeAny };
    SBTextGetEffectiveAttributes(text, 3, &groupFilter, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 0);
    assert(red.refcount == redHeldByText);

    // The range may begin before the code unit.
    SBTextGetEffectiveAttributes(text, 5, &idFilter, list, &rangeOffset, &rangeLength);
    assert(rangeOffset == 3 && rangeLength == 3);

    // Either part of the range may be left out.
    rangeOffset = SBInvalidIndex;
    SBTextGetEffectiveAttributes(text, 4, nullptr, list, &rangeOffset, nullptr);
    assert(rangeOffset == 3);
    rangeLength = 0;
    SBTextGetEffectiveAttributes(text, 4, nullptr, list, nullptr, &rangeLength);
    assert(rangeLength == 3);

    // Values in the list outlive edits of the text.
    SBTextGetEffectiveAttributes(text, 0, nullptr, list, nullptr, nullptr);
    SBTextDeleteCodeUnits(text, 0, 6);
    assert(SBAttributeListGetCount(list) == 2);
    assert(*static_cast<const CountedPointer *>(SBAttributeListGetValue(list, first)) == &red);
    assert(*static_cast<const CountedPointer *>(SBAttributeListGetValue(list, second)) == &red);

    // Clearing releases the values but keeps the list usable.
    auto redBeforeClear = red.refcount;
    SBAttributeListClear(list);
    assert(SBAttributeListGetCount(list) == 0);
    assert(red.refcount == redBeforeClear - 2);

    // Filling from a text with another registry rebinds the list, releasing its previous values
    // through the previous registry.
    auto otherText = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(otherText, "XY", 2);
    AttributeValue greenColor = "green";
    SBTextSetAttribute(otherText, 0, 2, AttributeID::Color, &greenColor);

    SBTextAppendCodeUnits(text, "Z", 1);
    SBTextSetAttribute(text, 0, 1, first, &redPointer);
    SBTextGetEffectiveAttributes(text, 0, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 1);

    auto redBeforeRebind = red.refcount;
    SBTextGetEffectiveAttributes(otherText, 0, nullptr, list, nullptr, nullptr);
    assert(red.refcount == redBeforeRebind - 1);
    assert(SBAttributeListGetCount(list) == 1);
    assert(*static_cast<const AttributeValue *>(
        SBAttributeListGetValue(list, AttributeID::Color)) == greenColor);

    // A retained list stays alive until its last release.
    auto retained = SBAttributeListRetain(list);
    assert(retained == list);
    SBAttributeListRelease(list);
    assert(SBAttributeListGetCount(retained) == 1);
    SBAttributeListRelease(retained);

    SBTextRelease(otherText);
    SBTextRelease(text);
    assert(red.refcount == 0);
    assert(blue.refcount == 0);

    SBTextConfigRelease(config);
    SBAttributeRegistryRelease(registry);
}

void TextTests::testAttributeRegistry() {
    const vector<SBAttributeInfo> attributes = {
        {"zeta", 3, SBAttributeScopeParagraph},
        {"alpha", 1, SBAttributeScopeCharacter},
        {"mu", 2, SBAttributeScopeCharacter}
    };
    auto registry = SBAttributeRegistryCreate(attributes.data(), attributes.size(),
        sizeof(void *), nullptr);
    assert(registry != nullptr);

    // Every name resolves to a distinct ID whose info matches the one passed in.
    vector<SBAttributeID> ids;
    for (const auto &attribute : attributes) {
        auto id = SBAttributeRegistryGetAttributeID(registry, attribute.name);
        assert(id != SBAttributeIDNone);
        for (auto other : ids) {
            assert(other != id);
        }
        ids.push_back(id);

        SBAttributeInfo info = { nullptr, 0, 0 };
        assert(SBAttributeRegistryGetAttributeInfo(registry, id, &info));
        assert(strcmp(info.name, attribute.name) == 0);
        assert(info.group == attribute.group);
        assert(info.scope == attribute.scope);
    }
    assert(SBAttributeRegistryGetAttributeID(registry, "unknown") == SBAttributeIDNone);

    // IDs not issued by the registry are rejected and leave the output untouched.
    SBAttributeInfo info = { "untouched", 0, 0 };
    assert(!SBAttributeRegistryGetAttributeInfo(registry, SBAttributeIDNone, &info));
    assert(!SBAttributeRegistryGetAttributeInfo(registry, 1000, &info));
    assert(strcmp(info.name, "untouched") == 0);

    SBAttributeRegistryRelease(registry);

    // An empty registry has no IDs.
    auto emptyRegistry = SBAttributeRegistryCreate(nullptr, 0, sizeof(void *), nullptr);
    assert(emptyRegistry != nullptr);
    assert(SBAttributeRegistryGetAttributeID(emptyRegistry, "alpha") == SBAttributeIDNone);
    assert(!SBAttributeRegistryGetAttributeInfo(emptyRegistry, 1, &info));
    SBAttributeRegistryRelease(emptyRegistry);
}

void TextTests::testParagraphUserInfoProvider() {
    // A provider registered on the config auto-populates every paragraph created from scratch,
    // giving distinct paragraphs distinct values.
    ProviderState state;

    auto retain = [](const void *value) -> const void * {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        v->refcount++;
        return value;
    };
    auto release = [](const void *value) {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        assert(v->refcount > 0);
        v->refcount--;
        if (v->refcount == 0) {
            v->state->liveCount--;
            delete v;
        }
    };
    auto provider = [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
        auto state = static_cast<ProviderState *>(context);
        state->callCount++;
        state->liveCount++;
        return new UserInfoValue{ 0, ++state->tagCounter, state };
    };

    auto config = SBTextConfigCreate();
    SBParagraphUserInfoProtocol protocol = { provider, retain, release };
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &state);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    assert(text != nullptr);

    auto content = "First paragraph.\nSecond paragraph.";
    SBTextAppendCodeUnits(text, content, 34);

    SBParagraphInfo firstInfo;
    SBTextGetParagraphInfo(text, 0, &firstInfo);
    assert(firstInfo.userInfo != nullptr);

    SBParagraphInfo secondInfo;
    SBTextGetParagraphInfo(text, 17, &secondInfo);
    assert(secondInfo.userInfo != nullptr);

    assert(firstInfo.userInfo != secondInfo.userInfo);
    assert(static_cast<const UserInfoValue *>(firstInfo.userInfo)->tag
        != static_cast<const UserInfoValue *>(secondInfo.userInfo)->tag);

    // Paragraphs can be walked by jumping from one paragraph's end to the next.
    SBParagraphInfo walkedInfo;
    SBTextGetParagraphInfo(text, 0, &walkedInfo);
    assert(walkedInfo.userInfo == firstInfo.userInfo);

    SBTextGetParagraphInfo(text, walkedInfo.offset + walkedInfo.length, &walkedInfo);
    assert(walkedInfo.offset == 17);
    assert(walkedInfo.userInfo == secondInfo.userInfo);

    // A provider that returns NULL leaves the paragraph's userInfo unset, without crashing later
    // queries.
    auto optOutConfig = SBTextConfigCreate();
    SBParagraphUserInfoProtocol optOutProtocol = {
        [](SBTextRef, SBUInteger, SBUInteger, void *) -> const void * { return nullptr; },
        nullptr, nullptr
    };
    SBTextConfigSetParagraphUserInfoProtocol(optOutConfig, &optOutProtocol, nullptr);

    auto optOutText = SBTextCreateMutable(SBStringEncodingUTF8, optOutConfig);
    SBTextAppendCodeUnits(optOutText, content, 34);

    SBParagraphInfo optOutInfo;
    SBTextGetParagraphInfo(optOutText, 0, &optOutInfo);
    assert(optOutInfo.userInfo == nullptr);

    SBTextRelease(optOutText);
    SBTextConfigRelease(optOutConfig);

    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextTests::testParagraphUserInfoInvalidation() {
    ProviderState state;

    auto retain = [](const void *value) -> const void * {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        v->refcount++;
        return value;
    };
    auto release = [](const void *value) {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        assert(v->refcount > 0);
        v->refcount--;
        if (v->refcount == 0) {
            v->state->liveCount--;
            delete v;
        }
    };
    auto provider = [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
        auto state = static_cast<ProviderState *>(context);
        state->callCount++;
        state->liveCount++;
        return new UserInfoValue{ 0, ++state->tagCounter, state };
    };

    auto config = SBTextConfigCreate();
    SBParagraphUserInfoProtocol protocol = { provider, retain, release };
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &state);
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, nullptr, 0);

    // Editing inside one paragraph regenerates only that paragraph; an untouched paragraph keeps
    // its userInfo identity.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
        assert(text != nullptr);

        auto content = "First\nSecond";
        SBTextAppendCodeUnits(text, content, 12);

        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, 0, &info);
        auto firstBefore = info.userInfo;

        SBTextGetParagraphInfo(text, 6, &info);
        auto secondBefore = info.userInfo;
        assert(firstBefore != nullptr && secondBefore != nullptr);

        // Captured before the edit releases secondBefore: comparing the freed pointer's address
        // afterward would be unreliable, since the allocator may hand the same address straight
        // back out to the freshly-provided replacement value.
        auto secondBeforeTag = static_cast<const UserInfoValue *>(secondBefore)->tag;

        SBTextInsertCodeUnits(text, 9, "XYZ", 3); // edit lands inside "Second", not at its boundary

        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.userInfo == firstBefore); // untouched paragraph: same value, not re-provided

        SBTextGetParagraphInfo(text, 6, &info);
        assert(info.userInfo != nullptr);
        assert(static_cast<const UserInfoValue *>(info.userInfo)->tag != secondBeforeTag); // regenerated

        SBTextRelease(text);
    }

    // A paragraph-scoped attribute change invalidates only the paragraph(s) it touches, without
    // any text re-segmentation.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
        assert(text != nullptr);

        auto content = "First paragraph.\nSecond paragraph.";
        SBTextAppendCodeUnits(text, content, 34);

        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, 0, &info);
        auto firstBefore = info.userInfo;

        SBTextGetParagraphInfo(text, 17, &info);
        auto secondBefore = info.userInfo;

        // Captured before the attribute change releases firstBefore (see the identical note in the
        // previous block: the freed address may be handed straight back to the replacement value).
        auto firstBeforeTag = static_cast<const UserInfoValue *>(firstBefore)->tag;

        AttributeValue centerAlign("center");
        SBTextSetAttribute(text, 0, 17, AttributeID::Alignment, &centerAlign); // first paragraph only

        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.userInfo != nullptr);
        assert(static_cast<const UserInfoValue *>(info.userInfo)->tag != firstBeforeTag); // re-provided

        SBTextGetParagraphInfo(text, 17, &info);
        assert(info.userInfo == secondBefore); // untouched, unaffected by the attribute change

        SBTextRelease(text);
    }

    // Batched edits defer re-segmentation, but the provider must still see every paragraph
    // provided exactly once by the time SBTextEndEditing() returns.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
        assert(text != nullptr);

        SBTextBeginEditing(text);
        SBTextAppendCodeUnits(text, "First", 5);
        SBTextAppendCodeUnits(text, "\nSecond", 7);
        SBTextEndEditing(text);

        SBParagraphInfo info;
        SBTextGetParagraphInfo(text, 0, &info);
        assert(info.userInfo != nullptr);

        SBTextGetParagraphInfo(text, 6, &info);
        assert(info.userInfo != nullptr);

        SBTextRelease(text);
    }

    SBTextConfigRelease(config);
}

void TextTests::testParagraphUserInfoCopySharing() {
    ProviderState state;

    auto retain = [](const void *value) -> const void * {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        v->refcount++;
        return value;
    };
    auto release = [](const void *value) {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        assert(v->refcount > 0);
        v->refcount--;
        if (v->refcount == 0) {
            v->state->liveCount--;
            delete v;
        }
    };
    auto provider = [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
        auto state = static_cast<ProviderState *>(context);
        state->callCount++;
        state->liveCount++;
        return new UserInfoValue{ 0, ++state->tagCounter, state };
    };

    auto config = SBTextConfigCreate();
    SBParagraphUserInfoProtocol protocol = { provider, retain, release };
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &state);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    assert(text != nullptr);

    auto content = "First paragraph.\nSecond paragraph.";
    SBTextAppendCodeUnits(text, content, 34);

    SBParagraphInfo sourceInfo;
    SBTextGetParagraphInfo(text, 0, &sourceInfo);
    assert(sourceInfo.userInfo != nullptr);
    auto sourceValue = static_cast<const UserInfoValue *>(sourceInfo.userInfo);
    assert(sourceValue->refcount == 1);

    auto callCountBeforeCopy = state.callCount;
    auto copy = SBTextCreateMutableCopy(text);
    assert(copy != nullptr);

    // Up-to-date paragraphs are shared (retained), not re-provided.
    assert(state.callCount == callCountBeforeCopy);

    SBParagraphInfo copyInfo;
    SBTextGetParagraphInfo(copy, 0, &copyInfo);
    assert(copyInfo.userInfo == sourceInfo.userInfo);
    assert(sourceValue->refcount == 2);

    SBTextRelease(copy);
    assert(sourceValue->refcount == 1); // back down: only the source's reference remains

    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextTests::testParagraphUserInfoProviderInCopy() {
    AttributeValue red("red");

    // Records whether the color is visible, and provides no user info, so that copies ask again.
    auto provider = [](SBTextRef text, SBUInteger offset, SBUInteger,
            void *context) -> const void * {
        auto sightings = static_cast<std::vector<bool> *>(context);
        auto value = SBTextGetAttributeAtIndex(text, offset, AttributeID::Color, nullptr, nullptr);
        sightings->push_back(value != nullptr);

        return nullptr;
    };
    SBParagraphUserInfoProtocol protocol = { provider, nullptr, nullptr };
    std::vector<bool> sightings;

    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, nullptr, 0);
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &sightings);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextBeginEditing(text);
    SBTextAppendCodeUnits(text, "abc", 3);
    SBTextSetAttribute(text, 0, 3, AttributeID::Color, &red);

    // A copy made in a batch of edits analyzes itself at once.
    auto editingCopy = SBTextCreateMutableCopy(text);
    assert(sightings == std::vector<bool>({true}));

    SBTextEndEditing(text);
    auto copy = SBTextCreateMutableCopy(text);
    assert(sightings == std::vector<bool>({true, true, true}));

    SBTextRelease(copy);
    SBTextRelease(editingCopy);
    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextTests::testParagraphAttributesAfterBoundaryEdit() {
    AttributeValue left("left");
    AttributeValue right("right");
    AttributeValue red("red");

    // Deleting a whole paragraph keeps the paragraph attributes of its neighbors.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "A\nB\nC", 5);
        SBTextSetAttribute(text, 0, 1, AttributeID::Alignment, &left);
        SBTextSetAttribute(text, 4, 1, AttributeID::Alignment, &right);

        SBTextDeleteCodeUnits(text, 2, 2); // "A\nC", no paragraphs merge

        verifyParagraphRanges(text, {{0, 2}, {2, 1}});
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 2, {{AttributeID::Alignment, left}}},
            {2, 1, {{AttributeID::Alignment, right}}}
        });

        SBTextRelease(text);
    }

    // Replacing a paragraph separator with another one keeps the paragraph attributes.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "AB\nCD", 5);
        SBTextSetAttribute(text, 0, 1, AttributeID::Alignment, &left);
        SBTextSetAttribute(text, 3, 1, AttributeID::Alignment, &right);

        SBTextReplaceCodeUnits(text, 2, 1, "\n", 1);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 3, {{AttributeID::Alignment, left}}},
            {3, 2, {{AttributeID::Alignment, right}}}
        });

        SBTextRelease(text);
    }

    // Deleting a separator merges the paragraphs, keeping the attributes of the first one.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "A\nB", 3);
        SBTextSetAttribute(text, 0, 1, AttributeID::Alignment, &left);
        SBTextSetAttribute(text, 2, 1, AttributeID::Alignment, &right);

        SBTextDeleteCodeUnits(text, 1, 1);

        verifyParagraphRanges(text, {{0, 2}});
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 2, {{AttributeID::Alignment, left}}}
        });

        SBTextRelease(text);
    }

    // A paragraph attribute that only the second paragraph has is dropped when they merge, while
    // character attributes stay where they are.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "A\nB", 3);
        SBTextSetAttribute(text, 2, 1, AttributeID::Alignment, &right);
        SBTextSetAttribute(text, 2, 1, AttributeID::Color, &red);

        SBTextDeleteCodeUnits(text, 1, 1);

        verifyParagraphRanges(text, {{0, 2}});
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {});
        verifyAttributeRuns(text, SBAttributeScopeCharacter, {
            {1, 1, {{AttributeID::Color, red}}}
        });

        SBTextRelease(text);
    }

    // Inserting at the start of a paragraph keeps the attributes of that paragraph.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "A\nB", 3);
        SBTextSetAttribute(text, 0, 1, AttributeID::Alignment, &left);
        SBTextSetAttribute(text, 2, 1, AttributeID::Alignment, &right);

        SBTextInsertCodeUnits(text, 2, "x", 1);

        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 2, {{AttributeID::Alignment, left}}},
            {2, 2, {{AttributeID::Alignment, right}}}
        });

        SBTextInsertCodeUnits(text, 2, "y\nz", 3); // "A\ny\nzxB"

        verifyParagraphRanges(text, {{0, 2}, {2, 2}, {4, 3}});
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 2, {{AttributeID::Alignment, left}}},
            {2, 5, {{AttributeID::Alignment, right}}}
        });

        SBTextRelease(text);
    }

    // Completing a CR LF sequence at the start of an edit merges the paragraphs.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "A\rB", 3);
        SBTextSetAttribute(text, 0, 1, AttributeID::Alignment, &left);
        SBTextSetAttribute(text, 2, 1, AttributeID::Alignment, &right);

        SBTextReplaceCodeUnits(text, 2, 1, "\n", 1);

        verifyParagraphRanges(text, {{0, 3}});
        verifyAttributeRuns(text, SBAttributeScopeParagraph, {
            {0, 3, {{AttributeID::Alignment, left}}}
        });

        SBTextRelease(text);
    }
}

void TextTests::testAttributesOfEmptiedText() {
    AttributeValue red("red");

    // Setting the code units removes all attributes.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "Hello World", 11);
        SBTextSetAttribute(text, 0, 11, AttributeID::Color, &red);

        SBTextSetCodeUnits(text, "New", 3);
        assert(SBTextGetCodeUnitCount(text) == 3);

        verifyAttributeRuns(text, SBAttributeScopeAny, {});

        SBTextRelease(text);
    }

    // The same holds in a batch of edits.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextBeginEditing(text);
        SBTextAppendCodeUnits(text, "Hello\nWorld", 11);
        SBTextSetAttribute(text, 0, 5, AttributeID::Color, &red);
        SBTextSetCodeUnits(text, "New\nText", 8);
        SBTextEndEditing(text);

        verifyParagraphRanges(text, {{0, 4}, {4, 4}});
        verifyAttributeRuns(text, SBAttributeScopeAny, {});

        SBTextRelease(text);
    }

    // Deleting all code units removes the attributes, even if a single run covers the text.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "Hello", 5);
        SBTextSetAttribute(text, 0, 5, AttributeID::Color, &red);

        SBTextDeleteCodeUnits(text, 0, 5);
        SBTextAppendCodeUnits(text, "World", 5);

        verifyAttributeRuns(text, SBAttributeScopeAny, {});

        SBTextRelease(text);
    }

    // The same holds if several runs cover the text.
    {
        auto text = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        assert(text != nullptr);

        SBTextAppendCodeUnits(text, "Hello", 5);
        SBTextSetAttribute(text, 0, 2, AttributeID::Color, &red);

        SBTextDeleteCodeUnits(text, 0, 5);
        SBTextAppendCodeUnits(text, "World", 5);

        verifyAttributeRuns(text, SBAttributeScopeAny, {});

        SBTextRelease(text);
    }
}

void TextTests::testAttributeValueRetention() {
    struct CountedValue {
        int refcount;
    };
    using CountedValueRef = CountedValue *;

    auto retain = [](const void *value) -> const void * {
        (*static_cast<const CountedValueRef *>(value))->refcount++;
        return value;
    };
    auto release = [](const void *value) {
        auto counted = *static_cast<const CountedValueRef *>(value);
        assert(counted->refcount > 0);
        counted->refcount--;
    };

    const vector<SBAttributeInfo> infos = {
        {AttributeName::Color, 1, SBAttributeScopeCharacter},
        {AttributeName::Alignment, 2, SBAttributeScopeParagraph}
    };
    SBAttributeValueProtocol protocol = { nullptr, retain, release };
    auto registry = SBAttributeRegistryCreate(infos.data(), infos.size(),
        sizeof(CountedValueRef), &protocol);
    auto colorID = SBAttributeRegistryGetAttributeID(registry, AttributeName::Color);
    auto alignmentID = SBAttributeRegistryGetAttributeID(registry, AttributeName::Alignment);

    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, registry, nullptr, 0);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    assert(text != nullptr);

    SBTextAppendCodeUnits(text, "A\nB\nC", 5);

    CountedValue color = { 0 };
    CountedValue left = { 0 };
    CountedValue right = { 0 };
    CountedValueRef colorRef = &color;
    CountedValueRef leftRef = &left;
    CountedValueRef rightRef = &right;

    // A removed value is no longer held by the text.
    SBTextSetAttribute(text, 0, 5, colorID, &colorRef);
    assert(color.refcount > 0);
    SBTextRemoveAttribute(text, 0, 5, colorID);
    assert(color.refcount == 0);

    // Values moved across paragraphs by an edit are not held once removed.
    SBTextSetAttribute(text, 0, 1, alignmentID, &leftRef);
    SBTextSetAttribute(text, 4, 1, alignmentID, &rightRef);
    SBTextDeleteCodeUnits(text, 1, 1); // "AB\nC", merging the first two paragraphs
    SBTextRemoveAttribute(text, 0, 4, alignmentID);
    assert(left.refcount == 0 && right.refcount == 0);

    // Releasing the text releases every value it holds.
    SBTextSetAttribute(text, 0, 4, colorID, &colorRef);
    SBTextSetAttribute(text, 0, 4, alignmentID, &leftRef);
    SBTextRelease(text);
    assert(color.refcount == 0 && left.refcount == 0);

    SBTextConfigRelease(config);
    SBAttributeRegistryRelease(registry);
}

void TextTests::testParagraphUserInfoLifecycle() {
    ProviderState state;

    auto retain = [](const void *value) -> const void * {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        v->refcount++;
        return value;
    };
    auto release = [](const void *value) {
        auto v = const_cast<UserInfoValue *>(static_cast<const UserInfoValue *>(value));
        assert(v->refcount > 0);
        v->refcount--;
        if (v->refcount == 0) {
            v->state->liveCount--;
            delete v;
        }
    };
    auto provider = [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
        auto state = static_cast<ProviderState *>(context);
        state->callCount++;
        state->liveCount++;
        return new UserInfoValue{ 0, ++state->tagCounter, state };
    };

    auto config = SBTextConfigCreate();
    SBParagraphUserInfoProtocol protocol = { provider, retain, release };
    SBTextConfigSetParagraphUserInfoProtocol(config, &protocol, &state);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    assert(text != nullptr);

    auto content = "P1\nP2\nP3\nP4";
    SBTextAppendCodeUnits(text, content, 11);

    assert(state.liveCount == 4); // one value per paragraph

    // Deleting a paragraph (merging two into one) releases the discarded paragraphs' userInfo.
    SBTextDeleteCodeUnits(text, 2, 5); // remove "\nP2\n", merging "P1" and "P3" into one paragraph
    assert(state.liveCount == 2); // "P1\nP3" (regenerated) + "P4" (untouched)

    // Releasing the text releases every remaining paragraph's userInfo exactly once.
    SBTextRelease(text);
    assert(state.liveCount == 0);

    SBTextConfigRelease(config);
}

void TextTests::testEqualityOfContent() {
    const string content = "abc \xD7\x90\xD7\x91 123\nsecond";
    const u16string content16 = u"abc \u05D0\u05D1 123\nsecond";
    const u32string content32 = U"abc \u05D0\u05D1 123\nsecond";

    const void *strings[] = { content.data(), content16.data(), content32.data() };
    const SBUInteger lengths[] = { content.size(), content16.size(), content32.size() };
    const SBStringEncoding encodings[] = {
        SBStringEncodingUTF8, SBStringEncodingUTF16, SBStringEncodingUTF32
    };
    const SBTextConfigRef configs[] = { DefaultTextConfig, nullptr };

    // Texts built separately from the same input are equal, as are their copies.
    for (auto config : configs) {
        for (size_t i = 0; i < 3; i++) {
            auto first = SBTextCreate(strings[i], lengths[i], encodings[i], config);
            auto second = SBTextCreate(strings[i], lengths[i], encodings[i], config);
            auto copy = SBTextCreateCopy(first);
            auto mutableCopy = SBTextCreateMutableCopy(first);

            verifyEquality(first, first, true);
            verifyEquality(first, second, true);
            verifyEquality(first, copy, true);
            verifyEquality(first, mutableCopy, true);

            SBTextRelease(mutableCopy);
            SBTextRelease(copy);
            SBTextRelease(second);
            SBTextRelease(first);
        }

        // Empty texts are equal, whether they never had content or lost it.
        auto untouched = SBTextCreateMutable(SBStringEncodingUTF8, config);
        auto created = SBTextCreate("", 0, SBStringEncodingUTF8, config);
        auto emptied = SBTextCreateMutable(SBStringEncodingUTF8, config);
        SBTextAppendCodeUnits(emptied, "abc", 3);
        SBTextDeleteCodeUnits(emptied, 0, 3);

        verifyEquality(untouched, created, true);
        verifyEquality(untouched, emptied, true);

        SBTextRelease(emptied);
        SBTextRelease(created);
        SBTextRelease(untouched);
    }

    // An edited text equals a freshly created one with the same content.
    auto edited = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(edited, "first third", 11);
    SBTextInsertCodeUnits(edited, 6, "second\n", 7);
    SBTextReplaceCodeUnits(edited, 0, 5, "1st", 3);
    SBTextDeleteCodeUnits(edited, 10, 1);
    SBTextAppendCodeUnits(edited, "!", 1);

    auto fresh = SBTextCreate("1st secondthird!", 16, SBStringEncodingUTF8, DefaultTextConfig);

    verifyEquality(edited, fresh, true);

    SBTextRelease(fresh);
    SBTextRelease(edited);
}

void TextTests::testEqualityOfDifferences() {
    auto verifyContents = [](const string &first, const string &second) {
        auto firstText = SBTextCreate(first.data(), first.size(), SBStringEncodingUTF8,
            DefaultTextConfig);
        auto secondText = SBTextCreate(second.data(), second.size(), SBStringEncodingUTF8,
            DefaultTextConfig);

        verifyEquality(firstText, secondText, false);

        SBTextRelease(secondText);
        SBTextRelease(firstText);
    };

    verifyContents("abc", "abd");
    verifyContents("abc", "xbc");
    verifyContents("abc", "abcd");
    verifyContents("", "a");
    // Precomposed and decomposed forms are not normalized.
    verifyContents("\xC3\xA9", "e\xCC\x81");
    // Different malformed bytes, although both decode to the replacement character.
    verifyContents("A\x80", "A\x81");

    // The same characters in different encodings, with the same code unit count.
    auto utf8Text = SBTextCreate("abc", 3, SBStringEncodingUTF8, nullptr);
    auto utf16Text = SBTextCreate(u"abc", 3, SBStringEncodingUTF16, nullptr);
    auto utf32Text = SBTextCreate(U"abc", 3, SBStringEncodingUTF32, nullptr);

    verifyEquality(utf8Text, utf16Text, false);
    verifyEquality(utf8Text, utf32Text, false);
    verifyEquality(utf16Text, utf32Text, false);

    SBTextRelease(utf32Text);
    SBTextRelease(utf16Text);
    SBTextRelease(utf8Text);

    // Different base levels, even where they resolve to the same levels.
    const SBLevel baseLevels[] = { SBLevelDefaultLTR, 0, SBLevelDefaultRTL };
    const char *contents[] = { "", "abc" };

    for (auto content : contents) {
        vector<SBTextRef> texts;

        for (auto baseLevel : baseLevels) {
            auto config = SBTextConfigCreate();
            SBTextConfigSetBaseLevel(config, baseLevel);
            auto text = SBTextCreate(content, strlen(content), SBStringEncodingUTF8, config);
            texts.push_back(text);
            SBTextConfigRelease(config);
        }

        for (size_t i = 0; i < texts.size(); i++) {
            for (size_t j = 0; j < texts.size(); j++) {
                verifyEquality(texts[i], texts[j], i == j);
            }
        }

        for (auto text : texts) {
            SBTextRelease(text);
        }
    }

    // Different registries, even if they were created alike and no attribute is set.
    const SBAttributeInfo infos[] = {
        {AttributeName::Color, 1, SBAttributeScopeCharacter},
        {AttributeName::Alignment, 2, SBAttributeScopeParagraph}
    };
    auto registry = SBAttributeRegistryCreate(infos, 2, sizeof(AttributeValue), nullptr);
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, registry, nullptr, 0);

    auto defaultText = SBTextCreate("abc", 3, SBStringEncodingUTF8, DefaultTextConfig);
    auto otherText = SBTextCreate("abc", 3, SBStringEncodingUTF8, config);
    auto plainText = SBTextCreate("abc", 3, SBStringEncodingUTF8, nullptr);

    verifyEquality(defaultText, otherText, false);
    verifyEquality(defaultText, plainText, false);

    SBTextRelease(plainText);
    SBTextRelease(otherText);
    SBTextRelease(defaultText);
    SBTextConfigRelease(config);
    SBAttributeRegistryRelease(registry);
}

void TextTests::testEqualityOfAttributes() {
    const string content = "abcdef\nghijkl\nmnopqr";
    AttributeValue red = "red";
    AttributeValue blue = "blue";

    auto first = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(first, content.data(), content.size());
    auto second = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(second, content.data(), content.size());

    // Attributes set in one text only.
    SBTextSetAttribute(first, 2, 6, AttributeID::Color, &red);
    verifyEquality(first, second, false);

    // The same attributes set in pieces, in another order.
    SBTextSetAttribute(second, 5, 3, AttributeID::Color, &red);
    SBTextSetAttribute(second, 2, 3, AttributeID::Color, &red);
    verifyEquality(first, second, true);

    // A different value.
    SBTextSetAttribute(second, 4, 1, AttributeID::Color, &blue);
    verifyEquality(first, second, false);
    SBTextSetAttribute(second, 4, 1, AttributeID::Color, &red);
    verifyEquality(first, second, true);

    // A range which is one code unit off, at either end.
    SBTextRemoveAttribute(second, 2, 1, AttributeID::Color);
    verifyEquality(first, second, false);
    SBTextSetAttribute(second, 2, 1, AttributeID::Color, &red);
    SBTextSetAttribute(second, 8, 1, AttributeID::Color, &red);
    verifyEquality(first, second, false);

    // A removed attribute is the same as one which was never set.
    SBTextRemoveAttribute(second, 8, 1, AttributeID::Color);
    verifyEquality(first, second, true);

    // A different attribute with the same value.
    SBTextRemoveAttribute(second, 0, content.size(), AttributeID::Color);
    SBTextSetAttribute(second, 2, 6, AttributeID::Alignment, &red);
    verifyEquality(first, second, false);

    // Paragraph attributes cover their whole paragraphs, whatever range was given.
    SBTextRemoveAttribute(second, 0, content.size(), AttributeID::Alignment);
    SBTextSetAttribute(second, 2, 6, AttributeID::Color, &red);
    SBTextSetAttribute(first, 9, 1, AttributeID::Alignment, &blue);
    SBTextSetAttribute(second, 7, 7, AttributeID::Alignment, &blue);
    verifyEquality(first, second, true);
    SBTextSetAttribute(second, 14, 1, AttributeID::Alignment, &blue);
    verifyEquality(first, second, false);

    SBTextRelease(second);
    SBTextRelease(first);

    // Runs which an edit brings together are joined, as if they had always been one.
    auto verifyJoined = [&red](SBMutableTextRef text, const string &content) {
        auto whole = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        SBTextAppendCodeUnits(whole, content.data(), content.size());
        SBTextSetAttribute(whole, 0, content.size(), AttributeID::Color, &red);

        SBUInteger rangeLength = 0;
        SBTextGetAttributeAtIndex(text, 0, AttributeID::Color, nullptr, &rangeLength);
        assert(rangeLength == content.size());
        verifyEquality(text, whole, true);

        SBTextRelease(whole);
    };

    auto deleted = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(deleted, "abcdef", 6);
    SBTextSetAttribute(deleted, 0, 2, AttributeID::Color, &red);
    SBTextSetAttribute(deleted, 4, 2, AttributeID::Color, &red);
    SBTextDeleteCodeUnits(deleted, 2, 2);
    verifyJoined(deleted, "abef");

    auto replaced = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(replaced, "abcdef", 6);
    SBTextSetAttribute(replaced, 0, 3, AttributeID::Color, &red);
    SBTextSetAttribute(replaced, 4, 2, AttributeID::Color, &red);
    SBTextReplaceCodeUnits(replaced, 2, 2, "xyz", 3);
    verifyJoined(replaced, "abxyzef");

    SBTextRelease(replaced);
    SBTextRelease(deleted);

    // Attributes of an edited text and of a freshly attributed one.
    auto edited = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(edited, "Hello", 5);
    SBTextSetAttribute(edited, 0, 5, AttributeID::Color, &red);
    SBTextAppendCodeUnits(edited, " World", 6);
    SBTextRemoveAttribute(edited, 5, 6, AttributeID::Color);
    SBTextDeleteCodeUnits(edited, 1, 3);

    auto fresh = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(fresh, "Ho World", 8);
    SBTextSetAttribute(fresh, 0, 2, AttributeID::Color, &red);

    verifyEquality(edited, fresh, true);

    SBTextRelease(fresh);
    SBTextRelease(edited);
}

void TextTests::testEqualityValueProtocol() {
    struct CountedValue {
        const char *name;
        int equalCount;
        int retainCount;
        int releaseCount;
    };
    using CountedValueRef = CountedValue *;

    auto equal = [](const void *first, const void *second) -> SBBoolean {
        auto value = *static_cast<const CountedValueRef *>(first);
        auto otherValue = *static_cast<const CountedValueRef *>(second);
        value->equalCount++;

        return strcmp(value->name, otherValue->name) == 0;
    };
    auto retain = [](const void *value) -> const void * {
        (*static_cast<const CountedValueRef *>(value))->retainCount++;
        return value;
    };
    auto release = [](const void *value) {
        (*static_cast<const CountedValueRef *>(value))->releaseCount++;
    };

    const SBAttributeInfo infos[] = {
        {AttributeName::Color, 1, SBAttributeScopeCharacter}
    };
    SBAttributeValueProtocol protocol = { equal, retain, release };
    auto registry = SBAttributeRegistryCreate(infos, 1, sizeof(CountedValueRef), &protocol);
    auto colorID = SBAttributeRegistryGetAttributeID(registry, AttributeName::Color);
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, registry, nullptr, 0);

    CountedValue red = { "red", 0, 0, 0 };
    CountedValue otherRed = { "red", 0, 0, 0 };
    CountedValueRef redRef = &red;
    CountedValueRef otherRedRef = &otherRed;

    auto first = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(first, "abcdef", 6);
    auto second = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(second, "abcdef", 6);
    auto third = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(third, "abcdeg", 6);

    SBTextSetAttribute(first, 0, 6, colorID, &redRef);
    SBTextSetAttribute(second, 0, 6, colorID, &otherRedRef);
    SBTextSetAttribute(third, 0, 6, colorID, &otherRedRef);

    auto retainCount = red.retainCount + otherRed.retainCount;
    auto releaseCount = red.releaseCount + otherRed.releaseCount;
    red.equalCount = 0;
    otherRed.equalCount = 0;

    // Values are not compared for the same object, nor when the code units differ.
    verifyEquality(first, first, true);
    verifyEquality(first, third, false);
    assert(red.equalCount == 0 && otherRed.equalCount == 0);

    // Distinct values are equal if the function of the protocol says so.
    verifyEquality(first, second, true);
    assert(red.equalCount + otherRed.equalCount > 0);

    otherRed.name = "blue";
    verifyEquality(first, second, false);
    otherRed.name = "red";

    // Comparing neither retains nor releases any value.
    assert(red.retainCount + otherRed.retainCount == retainCount);
    assert(red.releaseCount + otherRed.releaseCount == releaseCount);

    SBTextRelease(third);
    SBTextRelease(second);
    SBTextRelease(first);
    SBTextConfigRelease(config);
    SBAttributeRegistryRelease(registry);

    // Without a function, the bytes of the values are compared.
    const char redName[] = "red";
    const char otherRedName[] = "red";
    AttributeValue redValue = redName;
    AttributeValue otherRedValue = otherRedName;

    auto plain = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(plain, "abc", 3);
    auto otherPlain = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(otherPlain, "abc", 3);

    SBTextSetAttribute(plain, 0, 3, AttributeID::Color, &redValue);
    SBTextSetAttribute(otherPlain, 0, 3, AttributeID::Color, &otherRedValue);
    verifyEquality(plain, otherPlain, false);

    SBTextRelease(otherPlain);
    SBTextRelease(plain);
}

void TextTests::testEqualityState() {
    AttributeValue red = "red";

    // A text in a batch of edits can be compared with one that is not.
    auto editing = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(editing, "abc", 3);
    auto finished = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
    SBTextAppendCodeUnits(finished, "abc\nxyz", 7);
    SBTextSetAttribute(finished, 0, 2, AttributeID::Color, &red);
    SBTextSetAttribute(finished, 5, 1, AttributeID::Alignment, &red);

    SBTextBeginEditing(editing);
    SBTextAppendCodeUnits(editing, "\nxyz", 4);
    verifyEquality(editing, finished, false);
    SBTextSetAttribute(editing, 0, 2, AttributeID::Color, &red);
    SBTextSetAttribute(editing, 5, 1, AttributeID::Alignment, &red);
    verifyEquality(editing, finished, true);
    SBTextEndEditing(editing);
    verifyEquality(editing, finished, true);

    SBTextRelease(finished);
    SBTextRelease(editing);

    // The user infos of paragraphs and their providers do not matter.
    auto provider = [](SBTextRef, SBUInteger, SBUInteger, void *context) -> const void * {
        auto callCount = static_cast<int *>(context);
        (*callCount)++;

        return context;
    };
    SBParagraphUserInfoProtocol protocol = { provider, nullptr, nullptr };

    int firstCallCount = 0;
    int secondCallCount = 0;

    auto firstConfig = SBTextConfigCreate();
    auto secondConfig = SBTextConfigCreate();
    SBTextConfigSetParagraphUserInfoProtocol(firstConfig, &protocol, &firstCallCount);
    SBTextConfigSetParagraphUserInfoProtocol(secondConfig, &protocol, &secondCallCount);

    auto first = SBTextCreate("abc\nxyz", 7, SBStringEncodingUTF8, firstConfig);
    auto second = SBTextCreate("abc\nxyz", 7, SBStringEncodingUTF8, secondConfig);
    auto plain = SBTextCreate("abc\nxyz", 7, SBStringEncodingUTF8, nullptr);

    verifyEquality(first, second, true);
    verifyEquality(first, plain, true);
    assert(firstCallCount == 2 && secondCallCount == 2);

    SBTextRelease(plain);
    SBTextRelease(second);
    SBTextRelease(first);
    SBTextConfigRelease(secondConfig);
    SBTextConfigRelease(firstConfig);
}

void TextTests::testDefaultAttributeRuns() {
    AttributeValue red = "red";
    AttributeValue blue = "blue";
    AttributeValue left = "left";
    const SBDefaultAttribute defaults[] = {
        {AttributeID::Color, &red},
        {AttributeID::Alignment, &left}
    };
    auto config = SBTextConfigCreate();
    assert(SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, defaults, 2));

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(text, "abc\ndef", 7);

    const SBAttributeFilter colorID = {
        AttributeID::Color, SBAttributeGroupNone, SBAttributeScopeAny
    };
    const SBAttributeFilter colorGroup = { SBAttributeIDNone, 1, SBAttributeScopeAny };
    const SBAttributeFilter paragraphScope = {
        SBAttributeIDNone, SBAttributeGroupNone, SBAttributeScopeParagraph
    };
    const map<SBAttributeID, AttributeValue> redLeft = {
        {AttributeID::Color, red}, {AttributeID::Alignment, left}
    };
    const map<SBAttributeID, AttributeValue> blueLeft = {
        {AttributeID::Color, blue}, {AttributeID::Alignment, left}
    };

    // The defaults apply to a text without any attribute.
    verifyEffectiveRuns(text, nullptr, {{0, 7, redLeft}});

    // A value set to the default makes no difference to the runs.
    SBTextSetAttribute(text, 1, 2, AttributeID::Color, &red);
    verifyEffectiveRuns(text, nullptr, {{0, 7, redLeft}});
    verifyEffectiveRuns(text, &colorID, {{0, 7, {{AttributeID::Color, red}}}});

    // Another value splits them, for every filter which selects it.
    SBTextSetAttribute(text, 4, 1, AttributeID::Color, &blue);
    verifyEffectiveRuns(text, nullptr, {{0, 4, redLeft}, {4, 1, blueLeft}, {5, 2, redLeft}});

    const vector<AttributeRun> colorRuns = {
        {0, 4, {{AttributeID::Color, red}}},
        {4, 1, {{AttributeID::Color, blue}}},
        {5, 2, {{AttributeID::Color, red}}}
    };
    verifyEffectiveRuns(text, &colorID, colorRuns);
    verifyEffectiveRuns(text, &colorGroup, colorRuns);
    verifyEffectiveRuns(text, &paragraphScope, {{0, 7, {{AttributeID::Alignment, left}}}});

    // The point queries report what applies, over the stored range holding the code unit.
    auto list = SBAttributeListCreate();
    SBUInteger offset = 0;
    SBUInteger length = 0;

    auto defaultValue = SBTextGetAttributeAtIndex(text, 0, AttributeID::Color, &offset, &length);
    assert(*static_cast<const AttributeValue *>(defaultValue) == red);
    assert(offset == 0 && length == 1);
    SBTextGetEffectiveAttributes(text, 4, nullptr, list, &offset, &length);
    assert(offset == 4 && length == 1);
    assert(SBAttributeListGetCount(list) == 2);
    auto setValue = SBAttributeListGetValue(list, AttributeID::Color);
    assert(*static_cast<const AttributeValue *>(setValue) == blue);
    SBTextGetEffectiveAttributes(text, 0, &colorID, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 1);

    // The explicit query leaves out the defaults.
    SBTextGetExplicitAttributes(text, 0, nullptr, list, &offset, &length);
    assert(SBAttributeListGetCount(list) == 0);
    assert(offset == 0 && length == 1);
    SBTextGetExplicitAttributes(text, 1, nullptr, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 1);
    SBTextGetExplicitAttributes(text, 1, &paragraphScope, list, nullptr, nullptr);
    assert(SBAttributeListGetCount(list) == 0);

    // A run of one code unit reports what applies at it.
    assert(SBTextGetRunInfo(text, 0, 1, 0, nullptr, nullptr, nullptr, list) == 1);
    assert(SBAttributeListGetCount(list) == 2);
    auto value = SBAttributeListGetValue(list, AttributeID::Color);
    assert(*static_cast<const AttributeValue *>(value) == red);

    // A removed attribute reverts to its default.
    SBTextRemoveAttribute(text, 0, 7, AttributeID::Color);
    verifyEffectiveRuns(text, nullptr, {{0, 7, redLeft}});

    // Inserted code units do not get the defaults as set values.
    SBTextInsertCodeUnits(text, 0, "xy", 2);
    SBTextAppendCodeUnits(text, "z", 1);
    for (SBUInteger index : {0, 9}) {
        SBTextGetExplicitAttributes(text, index, nullptr, list, nullptr, nullptr);
        assert(SBAttributeListGetCount(list) == 0);
    }
    verifyEffectiveRuns(text, nullptr, {{0, 10, redLeft}});

    SBAttributeListRelease(list);
    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextTests::testDefaultParagraphAttributes() {
    AttributeValue left = "left";
    AttributeValue right = "right";
    const SBDefaultAttribute defaults[] = {
        {AttributeID::Alignment, &left}
    };
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, defaults, 1);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(text, "abc\ndef\nghi", 11);

    // Paragraphs set to the default run on into those which set nothing.
    SBTextSetAttribute(text, 5, 1, AttributeID::Alignment, &left);
    verifyEffectiveRuns(text, nullptr, {{0, 11, {{AttributeID::Alignment, left}}}});
    assert(SBTextGetRunInfo(text, 0, 11,
        SBTextRunBoundaryParagraph | SBTextRunBoundaryAttribute,
        nullptr, nullptr, nullptr, nullptr) == 4);

    SBTextSetAttribute(text, 9, 1, AttributeID::Alignment, &right);
    verifyEffectiveRuns(text, nullptr, {
        {0, 8, {{AttributeID::Alignment, left}}},
        {8, 3, {{AttributeID::Alignment, right}}}
    });

    // The first of joined paragraphs wins, and the default applies if it sets nothing.
    SBTextRemoveAttribute(text, 4, 4, AttributeID::Alignment);
    SBTextDeleteCodeUnits(text, 7, 1);

    auto list = SBAttributeListCreate();
    for (SBUInteger index : {4, 8}) {
        SBTextGetExplicitAttributes(text, index, nullptr, list, nullptr, nullptr);
        assert(SBAttributeListGetCount(list) == 0);
    }
    verifyEffectiveRuns(text, nullptr, {{0, 10, {{AttributeID::Alignment, left}}}});

    SBAttributeListRelease(list);
    SBTextRelease(text);
    SBTextConfigRelease(config);
}

void TextTests::testDefaultAttributeConfig() {
    AttributeValue red = "red";
    AttributeValue blue = "blue";
    AttributeValue left = "left";

    // The last value of an ID wins, and an unknown ID is skipped.
    const SBDefaultAttribute defaults[] = {
        {AttributeID::Alignment, &left},
        {AttributeID::Color, &blue},
        {99, &blue},
        {AttributeID::Color, &red}
    };
    const SBDefaultAttribute otherDefaults[] = {
        {AttributeID::Color, &blue}
    };
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, defaults, 4);

    auto verifyDefaults = [](SBTextRef text, const map<SBAttributeID, AttributeValue> &expected,
        const SBAttributeFilter *filter = nullptr) {
        // The list starts with other content.
        auto list = SBAttributeListCreate();
        auto other = SBTextCreateMutable(SBStringEncodingUTF8, DefaultTextConfig);
        SBTextAppendCodeUnits(other, "a", 1);
        AttributeValue green = "green";
        SBTextSetAttribute(other, 0, 1, AttributeID::Color, &green);
        SBTextGetEffectiveAttributes(other, 0, nullptr, list, nullptr, nullptr);

        SBTextGetDefaultAttributes(text, filter, list);

        map<SBAttributeID, AttributeValue> attributes;
        for (SBUInteger i = 0; i < SBAttributeListGetCount(list); i++) {
            auto item = reinterpret_cast<const AttributeItem *>(SBAttributeListGetItem(list, i));
            attributes[item->attributeID] = item->attributeValue;
        }
        assert(attributes == expected);

        SBTextRelease(other);
        SBAttributeListRelease(list);
    };

    auto text = SBTextCreate("abc", 3, SBStringEncodingUTF8, config);
    auto emptyText = SBTextCreateMutable(SBStringEncodingUTF8, config);
    const SBAttributeFilter paragraphScope = {
        SBAttributeIDNone, SBAttributeGroupNone, SBAttributeScopeParagraph
    };

    verifyDefaults(text, {{AttributeID::Color, red}, {AttributeID::Alignment, left}});
    verifyDefaults(text, {{AttributeID::Alignment, left}}, &paragraphScope);
    verifyDefaults(emptyText, {{AttributeID::Color, red}, {AttributeID::Alignment, left}});

    // A text keeps the defaults it was created with.
    SBTextConfigSetAttributeRegistry(config, DefaultAttributeRegistry, otherDefaults, 1);
    auto newText = SBTextCreate("abc", 3, SBStringEncodingUTF8, config);

    verifyDefaults(text, {{AttributeID::Color, red}, {AttributeID::Alignment, left}});
    verifyDefaults(newText, {{AttributeID::Color, blue}});

    // Copies have the same defaults.
    auto copy = SBTextCreateCopy(text);
    auto mutableCopy = SBTextCreateMutableCopy(text);
    verifyDefaults(copy, {{AttributeID::Color, red}, {AttributeID::Alignment, left}});
    verifyDefaults(mutableCopy, {{AttributeID::Color, red}, {AttributeID::Alignment, left}});
    verifyEquality(text, copy, true);
    verifyEquality(text, mutableCopy, true);

    // Texts with different defaults are unequal.
    verifyEquality(text, newText, false);
    auto plainText = SBTextCreate("abc", 3, SBStringEncodingUTF8, DefaultTextConfig);
    verifyEquality(text, plainText, false);
    verifyDefaults(plainText, {});

    // Equal defaults given apart are equal.
    auto otherConfig = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(otherConfig, DefaultAttributeRegistry, defaults, 4);
    auto sameText = SBTextCreateMutable(SBStringEncodingUTF8, otherConfig);
    SBTextAppendCodeUnits(sameText, "abc", 3);
    verifyEquality(text, sameText, true);

    // Setting a value to the default is not the same as not setting it.
    SBTextSetAttribute(sameText, 0, 3, AttributeID::Color, &red);
    verifyEquality(text, sameText, false);
    SBTextRemoveAttribute(sameText, 0, 3, AttributeID::Color);
    verifyEquality(text, sameText, true);

    // There are no defaults without any, without a known one, or without a registry.
    const SBDefaultAttribute unknown[] = {
        {99, &red}
    };
    const pair<SBAttributeRegistryRef, pair<const SBDefaultAttribute *, SBUInteger>> none[] = {
        {DefaultAttributeRegistry, {nullptr, 0}},
        {DefaultAttributeRegistry, {unknown, 1}},
        {nullptr, {defaults, 4}}
    };

    for (auto &entry : none) {
        assert(SBTextConfigSetAttributeRegistry(otherConfig, entry.first, entry.second.first,
            entry.second.second));
        auto bareText = SBTextCreate("abc", 3, SBStringEncodingUTF8, otherConfig);
        verifyDefaults(bareText, {});
        assert(SBTextGetAttributeAtIndex(bareText, 0, AttributeID::Color, nullptr, nullptr)
            == nullptr);
        if (entry.first) {
            verifyEquality(bareText, plainText, true);
        }
        SBTextRelease(bareText);
    }

    SBTextRelease(sameText);
    SBTextRelease(plainText);
    SBTextRelease(mutableCopy);
    SBTextRelease(copy);
    SBTextRelease(newText);
    SBTextRelease(emptyText);
    SBTextRelease(text);
    SBTextConfigRelease(otherConfig);
    SBTextConfigRelease(config);
}

void TextTests::testDefaultAttributeValues() {
    struct CountedValue {
        const char *name;
        int retainCount;
        int releaseCount;
    };
    using CountedValueRef = CountedValue *;

    auto equal = [](const void *first, const void *second) -> SBBoolean {
        return strcmp((*static_cast<const CountedValueRef *>(first))->name,
            (*static_cast<const CountedValueRef *>(second))->name) == 0;
    };
    auto retain = [](const void *value) -> const void * {
        (*static_cast<const CountedValueRef *>(value))->retainCount++;
        return value;
    };
    auto release = [](const void *value) {
        (*static_cast<const CountedValueRef *>(value))->releaseCount++;
    };

    const SBAttributeInfo infos[] = {
        {AttributeName::Color, 1, SBAttributeScopeCharacter}
    };
    SBAttributeValueProtocol protocol = { equal, retain, release };
    auto registry = SBAttributeRegistryCreate(infos, 1, sizeof(CountedValueRef), &protocol);
    auto colorID = SBAttributeRegistryGetAttributeID(registry, AttributeName::Color);

    CountedValue defaultRed = { "red", 0, 0 };
    CountedValue setRed = { "red", 0, 0 };
    CountedValueRef defaultRedRef = &defaultRed;
    CountedValueRef setRedRef = &setRed;

    const SBDefaultAttribute defaults[] = {
        {colorID, &defaultRedRef},
        {colorID, &defaultRedRef}
    };
    auto config = SBTextConfigCreate();
    SBTextConfigSetAttributeRegistry(config, registry, defaults, 2);

    auto text = SBTextCreateMutable(SBStringEncodingUTF8, config);
    SBTextAppendCodeUnits(text, "abcdef", 6);
    SBTextSetAttribute(text, 2, 2, colorID, &setRedRef);
    auto copy = SBTextCreateCopy(text);
    SBTextConfigSetAttributeRegistry(config, registry, defaults, 1);

    // Values which the protocol finds equal make one run, with the value at its start.
    auto list = SBAttributeListCreate();

    for (SBUInteger index : {0, 2}) {
        assert(SBTextGetRunInfo(copy, index, 6, SBTextRunBoundaryAttribute,
            nullptr, nullptr, nullptr, list) == 6 - index);
        auto value = SBAttributeListGetValue(list, colorID);
        assert(*static_cast<const CountedValueRef *>(value)
            == (index == 0 ? defaultRedRef : setRedRef));
    }

    SBTextGetDefaultAttributes(copy, nullptr, list);
    assert(SBAttributeListGetCount(list) == 1);

    SBAttributeListRelease(list);
    SBTextRelease(copy);
    SBTextRelease(text);
    SBTextConfigRelease(config);
    SBAttributeRegistryRelease(registry);

    // Every reference which was taken is dropped.
    assert(defaultRed.retainCount > 0 && defaultRed.retainCount == defaultRed.releaseCount);
    assert(setRed.retainCount > 0 && setRed.retainCount == setRed.releaseCount);
}

#ifdef STANDALONE_TESTING

int main(int argc, const char *argv[]) {
    TextTests textTests;
    textTests.run();

    return 0;
}

#endif
