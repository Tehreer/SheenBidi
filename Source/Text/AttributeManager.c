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

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <stddef.h>

#include <API/SBAssert.h>
#include <API/SBAttributeRegistry.h>
#include <Core/List.h>
#include <Text/AttributeDictionary.h>
#include <Text/TextAnalysis.h>

#include "AttributeManager.h"

#define GetEntry(manager, entryIndex)   ListGetRef(&(manager)->_entries, entryIndex)

static void InsertEntry(AttributeManagerRef manager, SBUInteger entryIndex, SBUInteger stringIndex,
    const AttributeDictionary *attributes)
{
    AttributeEntry attributeEntry;

    attributeEntry.index = stringIndex;
    AttributeDictionaryInitialize(&attributeEntry.attributes, manager->_registry);

    if (attributes) {
        AttributeDictionarySet(&attributeEntry.attributes, attributes);
    }

    ListInsert(&manager->_entries, entryIndex, &attributeEntry);
}

static void RemoveEntries(AttributeManagerRef manager, SBUInteger startIndex, SBUInteger entryCount)
{
    SBUInteger endIndex = startIndex + entryCount;
    SBUInteger entryIndex;

    for (entryIndex = startIndex; entryIndex < endIndex; entryIndex++) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);

        AttributeDictionaryFinalize(&attributeEntry->attributes);
    }

    ListRemoveRange(&manager->_entries, startIndex, entryCount);
}

static SBUInteger GetEntryEnd(AttributeManagerRef manager, SBUInteger entryIndex)
{
    SBUInteger nextEntryIndex = entryIndex + 1;
    SBUInteger entryEnd = manager->_stringLength;

    if (nextEntryIndex < manager->_entries.count) {
        entryEnd = GetEntry(manager, nextEntryIndex)->index;
    }

    return entryEnd;
}

/* Returns the last entry starting at or before the string index; the first one starts at zero */
static SBUInteger FindEntryIndex(AttributeManagerRef manager, SBUInteger stringIndex)
{
    SBUInteger lowIndex = 1;
    SBUInteger highIndex = manager->_entries.count;

    while (lowIndex < highIndex) {
        SBUInteger midIndex = lowIndex + (highIndex - lowIndex) / 2;

        if (GetEntry(manager, midIndex)->index <= stringIndex) {
            lowIndex = midIndex + 1;
        } else {
            highIndex = midIndex;
        }
    }

    return lowIndex - 1;
}

/* Moves the entries from a list index by the change in length of an edit before them */
static void ShiftEntries(AttributeManagerRef manager, SBUInteger entryIndex, SBUInteger oldLength,
    SBUInteger newLength)
{
    SBUInteger entryCount = manager->_entries.count;

    for (; entryIndex < entryCount; entryIndex++) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);

        attributeEntry->index = attributeEntry->index - oldLength + newLength;
    }
}

/* Makes an entry start at the string index, returning its list index */
static SBUInteger SplitEntry(AttributeManagerRef manager, SBUInteger stringIndex)
{
    SBUInteger entryIndex = manager->_entries.count;

    if (stringIndex < manager->_stringLength) {
        AttributeEntry *attributeEntry;

        entryIndex = FindEntryIndex(manager, stringIndex);
        attributeEntry = GetEntry(manager, entryIndex);

        if (attributeEntry->index != stringIndex) {
            entryIndex += 1;
            InsertEntry(manager, entryIndex, stringIndex, &attributeEntry->attributes);
        }
    }

    return entryIndex;
}

/* Joins the neighboring entries with equal attributes that meet within [startIndex, endIndex] */
static void JoinEqualEntries(AttributeManagerRef manager, SBUInteger startIndex,
    SBUInteger endIndex)
{
    SBUInteger entryIndex = manager->_entries.count - 1;

    if (endIndex < manager->_stringLength) {
        entryIndex = FindEntryIndex(manager, endIndex);
    }

    while (entryIndex > 0) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);
        AttributeEntry *previousEntry;
        const AttributeDictionary *attributes;
        const AttributeDictionary *previousAttributes;

        if (attributeEntry->index < startIndex) {
            break;
        }

        previousEntry = GetEntry(manager, entryIndex - 1);
        attributes = &attributeEntry->attributes;
        previousAttributes = &previousEntry->attributes;

        if (AttributeDictionaryMatchAll(attributes, NULL, previousAttributes, NULL)) {
            RemoveEntries(manager, entryIndex, 1);
        }

        entryIndex -= 1;
    }
}

/* Replaces the paragraph attributes over a range, keeping the character attributes */
static void ReplaceParagraphAttributesOverRange(AttributeManagerRef manager, SBUInteger startIndex,
    SBUInteger endIndex, const AttributeDictionary *paragraphAttributes)
{
    SBAttributeFilter characterFilter;
    AttributeDictionary entryAttributes;
    SBUInteger startEntryIndex;
    SBUInteger endEntryIndex;
    SBUInteger entryIndex;

    characterFilter.attributeID = SBAttributeIDNone;
    characterFilter.group = SBAttributeGroupNone;
    characterFilter.scope = SBAttributeScopeCharacter;

    AttributeDictionaryInitialize(&entryAttributes, manager->_registry);

    startEntryIndex = SplitEntry(manager, startIndex);
    endEntryIndex = SplitEntry(manager, endIndex);

    for (entryIndex = startEntryIndex; entryIndex < endEntryIndex; entryIndex++) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);

        AttributeDictionaryFilter(&attributeEntry->attributes, &characterFilter, &entryAttributes);
        AttributeDictionaryMerge(&entryAttributes, paragraphAttributes);
        AttributeDictionarySet(&attributeEntry->attributes, &entryAttributes);
    }

    AttributeDictionaryFinalize(&entryAttributes);
    JoinEqualEntries(manager, startIndex, endIndex);
}

static TextParagraphRef GetParagraph(AttributeManagerRef manager, SBUInteger stringIndex)
{
    TextAnalysisRef analysis = manager->analysis;
    SBUInteger paragraphIndex;

    paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, stringIndex);

    return ListGetRef(&analysis->paragraphs, paragraphIndex);
}

/*
 * Gives the code units of a paragraph from a merge point on the paragraph attributes of its first
 * code unit, so that the paragraph before the merge point wins.
 */
static void ApplyFirstParagraphAttributes(AttributeManagerRef manager, SBUInteger mergePoint,
    const SBAttributeFilter *paragraphFilter)
{
    TextParagraphRef paragraph = GetParagraph(manager, mergePoint);
    SBUInteger paragraphEnd = paragraph->index + paragraph->length;
    AttributeEntry *firstEntry;
    AttributeDictionary paragraphAttributes;

    AttributeDictionaryInitialize(&paragraphAttributes, manager->_registry);

    firstEntry = AttributeManagerFindEntry(manager, paragraph->index, NULL, NULL);
    AttributeDictionaryFilter(&firstEntry->attributes, paragraphFilter, &paragraphAttributes);
    ReplaceParagraphAttributesOverRange(manager, mergePoint, paragraphEnd, &paragraphAttributes);

    AttributeDictionaryFinalize(&paragraphAttributes);
}

static SBBoolean IsParagraphStart(AttributeManagerRef manager, SBUInteger stringIndex)
{
    SBBoolean isParagraphStart = SBTrue;

    if (stringIndex > 0) {
        TextParagraphRef paragraph = GetParagraph(manager, stringIndex - 1);

        isParagraphStart = (paragraph->index + paragraph->length == stringIndex);
    }

    return isParagraphStart;
}

/* Unifies the paragraph attributes around a merge point if an edit joined paragraphs there */
static void UnifyParagraphAttributes(AttributeManagerRef manager, SBUInteger mergePoint)
{
    if (!IsParagraphStart(manager, mergePoint)) {
        SBAttributeFilter filter;
        AttributeEntry *precedingEntry;
        AttributeEntry *followingEntry;

        filter.attributeID = SBAttributeIDNone;
        filter.group = SBAttributeGroupNone;
        filter.scope = SBAttributeScopeParagraph;

        precedingEntry = AttributeManagerFindEntry(manager, mergePoint - 1, NULL, NULL);
        followingEntry = AttributeManagerFindEntry(manager, mergePoint, NULL, NULL);

        if (precedingEntry != followingEntry) {
            const AttributeDictionary *precedingAttributes = &precedingEntry->attributes;
            const AttributeDictionary *followingAttributes = &followingEntry->attributes;
            SBBoolean isMatching = AttributeDictionaryMatchAll(precedingAttributes, &filter,
                followingAttributes, NULL);

            if (!isMatching) {
                ApplyFirstParagraphAttributes(manager, mergePoint, &filter);
            }
        }
    }
}

/*
 * Paragraphs can be joined at either end of an edit, or a few code units after it when a separator
 * of malformed text decodes differently. Code units of different paragraph attributes are always
 * in different entries, so only the entry boundaries need a check.
 */
static void UnifyParagraphAttributesAroundEdit(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length)
{
    const SBUInteger maxCodepointLength = 4;
    SBUInteger stringLength = manager->_stringLength;
    SBUInteger windowEnd = index + length + maxCodepointLength;
    SBUInteger mergePoint = index;

    while (mergePoint <= windowEnd && mergePoint < stringLength) {
        SBUInteger entryEnd;

        UnifyParagraphAttributes(manager, mergePoint);
        AttributeManagerFindEntry(manager, mergePoint, NULL, &entryEnd);

        mergePoint = entryEnd;
    }
}

static void PutAttributeOverRange(AttributeManagerRef manager, SBUInteger startIndex,
    SBUInteger endIndex, SBAttributeID attributeID, const void *attributeValue)
{
    SBUInteger startEntryIndex = SplitEntry(manager, startIndex);
    SBUInteger endEntryIndex = SplitEntry(manager, endIndex);
    SBUInteger entryIndex;

    for (entryIndex = startEntryIndex; entryIndex < endEntryIndex; entryIndex++) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);

        AttributeDictionaryPut(&attributeEntry->attributes, attributeID, attributeValue);
    }

    JoinEqualEntries(manager, startIndex, endIndex);
}

/* Widens a range to the paragraphs it covers */
static void ExpandToParagraphs(AttributeManagerRef manager, SBUInteger *startIndex,
    SBUInteger *endIndex)
{
    TextParagraphRef firstParagraph = GetParagraph(manager, *startIndex);
    TextParagraphRef lastParagraph = GetParagraph(manager, *endIndex - 1);

    *startIndex = firstParagraph->index;
    *endIndex = lastParagraph->index + lastParagraph->length;
}

static const SBAttributeInfo *GetAttributeInfo(AttributeManagerRef manager,
    SBAttributeID attributeID)
{
    const SBAttributeInfo *attributeInfo = NULL;

    if (manager->_registry) {
        attributeInfo = SBAttributeRegistryGetInfoReference(manager->_registry, attributeID);
    }

    return attributeInfo;
}

static void RemoveAttributeOverRange(AttributeManagerRef manager, SBUInteger startIndex,
    SBUInteger endIndex, SBAttributeID attributeID)
{
    SBUInteger startEntryIndex = SplitEntry(manager, startIndex);
    SBUInteger endEntryIndex = SplitEntry(manager, endIndex);
    SBUInteger entryIndex;

    for (entryIndex = startEntryIndex; entryIndex < endEntryIndex; entryIndex++) {
        AttributeEntry *attributeEntry = GetEntry(manager, entryIndex);

        AttributeDictionaryRemove(&attributeEntry->attributes, attributeID);
    }

    JoinEqualEntries(manager, startIndex, endIndex);
}

/* Narrows a range to the paragraphs it covers whole, which may leave it empty */
static void ShrinkToParagraphs(AttributeManagerRef manager, SBUInteger *startIndex,
    SBUInteger *endIndex)
{
    TextParagraphRef firstParagraph = GetParagraph(manager, *startIndex);
    TextParagraphRef lastParagraph = GetParagraph(manager, *endIndex - 1);

    if (firstParagraph->index < *startIndex) {
        *startIndex = firstParagraph->index + firstParagraph->length;
    }
    if (lastParagraph->index + lastParagraph->length > *endIndex) {
        *endIndex = lastParagraph->index;
    }
}

/*
 * Moves `runStart` to the end of the run over which the attributes matching a filter stay the
 * same, stopping at `rangeEnd`, and returns the entry at the start of the run.
 */
static AttributeEntry *MoveToRunEnd(AttributeManagerRef manager, SBUInteger *runStart,
    SBUInteger rangeEnd, const SBAttributeFilter *filter)
{
    SBAttributeListRef defaultList = manager->defaultAttributes;
    SBUInteger entryIndex;
    AttributeEntry *firstEntry;
    const AttributeDictionary *runAttributes;

    firstEntry = AttributeManagerFindEntry(manager, *runStart, &entryIndex, runStart);
    runAttributes = &firstEntry->attributes;

    while (*runStart < rangeEnd) {
        AttributeEntry *nextEntry;

        entryIndex += 1;
        nextEntry = GetEntry(manager, entryIndex);

        if (!AttributeDictionaryMatchAll(runAttributes, filter, &nextEntry->attributes,
                defaultList)) {
            break;
        }

        *runStart = GetEntryEnd(manager, entryIndex);
    }

    if (*runStart > rangeEnd) {
        *runStart = rangeEnd;
    }

    return firstEntry;
}

/* Checks whether two managers of the same registry have equal defaults */
static SBBoolean HasEqualDefaults(const AttributeManager *manager,
    const AttributeManager *otherManager)
{
    SBAttributeListRef defaultList = manager->defaultAttributes;
    SBAttributeListRef otherDefaultList = otherManager->defaultAttributes;
    SBBoolean isEqual = (defaultList == otherDefaultList);

    /* A list is never empty, so it cannot equal a missing one */
    if (!isEqual && defaultList && otherDefaultList) {
        AttributeDictionary defaultDictionary;
        AttributeDictionary otherDefaultDictionary;

        AttributeDictionaryInitializeWithList(&defaultDictionary, defaultList);
        AttributeDictionaryInitializeWithList(&otherDefaultDictionary, otherDefaultList);

        isEqual = AttributeDictionaryMatchAll(&defaultDictionary, NULL, &otherDefaultDictionary,
            NULL);

        AttributeDictionaryFinalize(&defaultDictionary);
        AttributeDictionaryFinalize(&otherDefaultDictionary);
    }

    return isEqual;
}

/* =========================================================================
 * Attribute Manager Implementation
 * ========================================================================= */

SB_INTERNAL void AttributeManagerInitialize(AttributeManagerRef manager, TextAnalysisRef analysis,
    SBAttributeRegistryRef registry, SBAttributeListRef defaultList)
{
    manager->analysis = analysis;
    manager->_registry = registry;
    manager->defaultAttributes = NULL;
    manager->_stringLength = 0;

    if (defaultList) {
        manager->defaultAttributes = SBAttributeListRetain(defaultList);
    }

    if (registry) {
        ListInitialize(&manager->_entries, sizeof(AttributeEntry));
        InsertEntry(manager, 0, 0, NULL);
    }
}

SB_INTERNAL void AttributeManagerFinalize(AttributeManagerRef manager)
{
    if (manager->defaultAttributes) {
        SBAttributeListRelease(manager->defaultAttributes);
    }
    if (manager->_registry) {
        RemoveEntries(manager, 0, manager->_entries.count);
        ListFinalize(&manager->_entries);
    }
}

SB_INTERNAL void AttributeManagerCopyAttributes(AttributeManagerRef manager,
    const AttributeManager *sourceManager)
{
    if (manager->_registry) {
        SBUInteger entryCount = sourceManager->_entries.count;
        SBUInteger entryIndex;

        RemoveEntries(manager, 0, manager->_entries.count);

        for (entryIndex = 0; entryIndex < entryCount; entryIndex++) {
            const AttributeEntry *sourceEntry = ListGetRef(&sourceManager->_entries, entryIndex);

            InsertEntry(manager, entryIndex, sourceEntry->index, &sourceEntry->attributes);
        }

        manager->_stringLength = sourceManager->_stringLength;
    }
}

SB_INTERNAL SBBoolean AttributeManagerIsEqual(const AttributeManager *manager,
    const AttributeManager *otherManager)
{
    SBBoolean isEqual = SBTrue;

    /* The managers MUST have the same registry. */
    SBAssert(manager->_registry == otherManager->_registry);

    /* Without a registry, there are no attributes, and neither entries nor a length are kept */
    if (manager->_registry) {
        SBUInteger entryCount = manager->_entries.count;
        SBUInteger entryIndex;

        /* The lengths MUST be the same. */
        SBAssert(manager->_stringLength == otherManager->_stringLength);

        /* Equal neighbors are always joined, so equal attributes make the same entries */
        isEqual = (entryCount == otherManager->_entries.count
            && HasEqualDefaults(manager, otherManager));

        for (entryIndex = 0; isEqual && entryIndex < entryCount; entryIndex++) {
            const AttributeEntry *attributeEntry;
            const AttributeEntry *otherAttributeEntry;

            attributeEntry = GetEntry(manager, entryIndex);
            otherAttributeEntry = GetEntry(otherManager, entryIndex);

            isEqual = (attributeEntry->index == otherAttributeEntry->index
                && AttributeDictionaryMatchAll(&attributeEntry->attributes, NULL,
                    &otherAttributeEntry->attributes, NULL));
        }
    }

    return isEqual;
}

SB_INTERNAL AttributeEntry *AttributeManagerFindEntry(AttributeManagerRef manager,
    SBUInteger stringIndex, SBUInteger *entryIndex, SBUInteger *entryEnd)
{
    SBUInteger foundIndex;

    /* The string index MUST be valid. */
    SBAssert(stringIndex < manager->_stringLength);

    foundIndex = FindEntryIndex(manager, stringIndex);

    if (entryIndex) {
        *entryIndex = foundIndex;
    }
    if (entryEnd) {
        *entryEnd = GetEntryEnd(manager, foundIndex);
    }

    return GetEntry(manager, foundIndex);
}

SB_INTERNAL void AttributeManagerReplaceRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger oldLength, SBUInteger newLength)
{
    if (oldLength == 0) {
        AttributeManagerInsertRange(manager, index, newLength);
    } else if (newLength == 0) {
        AttributeManagerDeleteRange(manager, index, oldLength);
    } else if (manager->_registry) {
        SBUInteger startEntryIndex = SplitEntry(manager, index);
        SBUInteger endEntryIndex = SplitEntry(manager, index + oldLength);

        /* The new code units take the attributes of the first replaced code unit */
        startEntryIndex += 1;
        RemoveEntries(manager, startEntryIndex, endEntryIndex - startEntryIndex);
        ShiftEntries(manager, startEntryIndex, oldLength, newLength);
        manager->_stringLength = manager->_stringLength - oldLength + newLength;

        JoinEqualEntries(manager, index, index + newLength);
        UnifyParagraphAttributesAroundEdit(manager, index, newLength);
    }
}

SB_INTERNAL void AttributeManagerInsertRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length)
{
    if (manager->_registry && length > 0) {
        SBUInteger entryIndex = FindEntryIndex(manager, index);
        AttributeEntry *attributeEntry;

        attributeEntry = GetEntry(manager, entryIndex);

        /*
         * The new code units take the attributes of the previous code unit, or of the next one at
         * the start of a paragraph, by growing the entry holding that code unit.
         */
        if (attributeEntry->index != index || IsParagraphStart(manager, index)) {
            entryIndex += 1;
        }

        ShiftEntries(manager, entryIndex, 0, length);
        manager->_stringLength += length;

        UnifyParagraphAttributesAroundEdit(manager, index, length);
    }
}

SB_INTERNAL void AttributeManagerDeleteRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length)
{
    if (manager->_registry && length > 0) {
        SBUInteger startEntryIndex = SplitEntry(manager, index);
        SBUInteger endEntryIndex = SplitEntry(manager, index + length);

        RemoveEntries(manager, startEntryIndex, endEntryIndex - startEntryIndex);
        ShiftEntries(manager, startEntryIndex, length, 0);
        manager->_stringLength -= length;

        if (manager->_entries.count == 0) {
            InsertEntry(manager, 0, 0, NULL);
        }

        JoinEqualEntries(manager, index, index);
        UnifyParagraphAttributesAroundEdit(manager, index, 0);
    }
}

SB_INTERNAL void AttributeManagerSetAttribute(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length, SBAttributeID attributeID, const void *attributeValue)
{
    const SBAttributeInfo *attributeInfo;

    /* The range MUST NOT be empty. */
    SBAssert(length > 0);

    attributeInfo = GetAttributeInfo(manager, attributeID);

    if (attributeInfo) {
        TextAnalysisRef analysis = manager->analysis;
        SBUInteger startIndex = index;
        SBUInteger endIndex = index + length;

        if (attributeInfo->scope == SBAttributeScopeParagraph) {
            ExpandToParagraphs(manager, &startIndex, &endIndex);
        }

        PutAttributeOverRange(manager, startIndex, endIndex, attributeID, attributeValue);
        TextAnalysisInvalidateParagraphUserInfo(analysis, startIndex, endIndex - startIndex);
    }
}

SB_INTERNAL void AttributeManagerRemoveAttribute(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length, SBAttributeID attributeID)
{
    const SBAttributeInfo *attributeInfo;

    /* The range MUST NOT be empty. */
    SBAssert(length > 0);

    attributeInfo = GetAttributeInfo(manager, attributeID);

    if (attributeInfo) {
        TextAnalysisRef analysis = manager->analysis;
        SBUInteger startIndex = index;
        SBUInteger endIndex = index + length;

        if (attributeInfo->scope == SBAttributeScopeParagraph) {
            ShrinkToParagraphs(manager, &startIndex, &endIndex);
        }

        if (startIndex < endIndex) {
            RemoveAttributeOverRange(manager, startIndex, endIndex, attributeID);
            TextAnalysisInvalidateParagraphUserInfo(analysis, startIndex, endIndex - startIndex);
        }
    }
}

SB_INTERNAL SBBoolean AttributeManagerGetOnwardRun(AttributeManagerRef manager,
    SBUInteger *runStart, SBUInteger rangeEnd, const SBAttributeFilter *filter,
    AttributeDictionaryRef runAttributes)
{
    SBBoolean hasRun = (*runStart < rangeEnd);

    if (hasRun) {
        AttributeEntry *runEntry = MoveToRunEnd(manager, runStart, rangeEnd, filter);

        if (runAttributes) {
            AttributeDictionaryFilterWithDefaults(&runEntry->attributes, filter,
                manager->defaultAttributes, runAttributes);
        }
    } else if (runAttributes) {
        AttributeDictionaryClear(runAttributes);
    }

    return hasRun;
}

#endif
