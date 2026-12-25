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
#include <API/SBAttributeInfo.h>
#include <API/SBAttributeList.h>
#include <API/SBAttributeRegistry.h>
#include <API/SBLine.h>
#include <API/SBParagraph.h>
#include <API/SBTextConfig.h>
#include <Core/List.h>
#include <Core/Object.h>
#include <Text/AttributeDictionary.h>
#include <Text/AttributeManager.h>
#include <Text/BidiTypesBuffer.h>
#include <Text/TextAnalysis.h>
#include <Text/TextBuffer.h>

#include "SBText.h"

/**
 * Returns the paragraph containing a code unit.
 */
static TextParagraphRef GetCodeUnitParagraph(SBTextRef text, SBUInteger codeUnitIndex)
{
    TextAnalysisRef analysis = (TextAnalysisRef)&text->analysis;
    SBUInteger paragraphIndex;

    paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, codeUnitIndex);

    return ListGetRef(&analysis->paragraphs, paragraphIndex);
}

/**
 * Reports a range through optional out-parameters, as an offset and a length.
 */
static void SetReportedRange(SBUInteger startIndex, SBUInteger endIndex, SBUInteger *rangeOffset,
    SBUInteger *rangeLength)
{
    if (rangeOffset) {
        *rangeOffset = startIndex;
    }
    if (rangeLength) {
        *rangeLength = endIndex - startIndex;
    }
}

/**
 * Puts the attributes at an index in a list, if given, and returns the end of the run from the
 * index up to `rangeEnd` over which they stay the same, if the run has to end with them.
 */
static SBUInteger GetAttributeRunEnd(SBTextRef text, SBUInteger runStart, SBUInteger rangeEnd,
    SBTextRunBoundary boundaries, const SBAttributeFilter *filter, SBAttributeListRef attributeList)
{
    AttributeManagerRef manager = (AttributeManagerRef)&text->attributeManager;
    SBAttributeRegistryRef registry = text->attributeRegistry;
    SBBoolean endsWithAttributes = ((boundaries & SBTextRunBoundaryAttribute) != 0);
    SBUInteger runEnd = rangeEnd;

    if (registry && (attributeList || endsWithAttributes)) {
        SBUInteger attributeRunEnd = runStart;
        SBUInteger runLimit = runStart + 1;
        AttributeDictionaryRef runAttributes = NULL;
        AttributeDictionary attributeDictionary;

        /* Look past the entry at the index only if the run has to end with the attributes */
        if (endsWithAttributes) {
            runLimit = rangeEnd;
        }

        if (attributeList) {
            SBAttributeListBindRegistry(attributeList, registry);
            AttributeDictionaryInitializeWithList(&attributeDictionary, attributeList);
            runAttributes = &attributeDictionary;
        }

        AttributeManagerGetOnwardRun(manager, &attributeRunEnd, runLimit, filter, runAttributes);

        if (endsWithAttributes) {
            runEnd = attributeRunEnd;
        }
        if (runAttributes) {
            AttributeDictionaryFinalize(runAttributes);
        }
    } else if (attributeList) {
        SBAttributeListClear(attributeList);
    }

    return runEnd;
}

/**
 * Returns the first index from `startIndex` up to `endIndex` of a paragraph where the level or the
 * script, as selected by `boundaries`, stops matching those of the run.
 */
static SBUInteger FindPropertyChange(TextParagraphRef paragraph, SBUInteger startIndex,
    SBUInteger endIndex, SBTextRunBoundary boundaries, SBLevel runLevel, SBScript runScript)
{
    const SBLevel *levels = paragraph->bidiParagraph->fixedLevels;
    const SBScript *scripts = paragraph->scripts.items;
    SBUInteger paragraphStart = paragraph->index;
    SBBoolean checksLevel = ((boundaries & SBTextRunBoundaryLevel) != 0);
    SBBoolean checksScript = ((boundaries & SBTextRunBoundaryScript) != 0);
    SBUInteger codeUnitIndex;

    for (codeUnitIndex = startIndex; codeUnitIndex < endIndex; codeUnitIndex++) {
        SBUInteger paragraphOffset = codeUnitIndex - paragraphStart;
        SBBoolean isLevelChanged = (checksLevel && levels[paragraphOffset] != runLevel);
        SBBoolean isScriptChanged = (checksScript && scripts[paragraphOffset] != runScript);

        if (isLevelChanged || isScriptChanged) {
            break;
        }
    }

    return codeUnitIndex;
}

/**
 * Returns the end of the run from `runStart` up to `rangeEnd` over which the paragraph, the level
 * and the script stay the same, as selected by `boundaries`.
 */
static SBUInteger GetAnalysisRunEnd(SBTextRef text, SBUInteger runStart, SBUInteger rangeEnd,
    SBTextRunBoundary boundaries, SBLevel runLevel, SBScript runScript)
{
    const SBTextRunBoundary propertyBoundaries = SBTextRunBoundaryLevel
                                               | SBTextRunBoundaryScript;
    TextAnalysisRef analysis = (TextAnalysisRef)&text->analysis;
    SBBoolean endsWithParagraph = ((boundaries & SBTextRunBoundaryParagraph) != 0);
    SBBoolean checksProperties = ((boundaries & propertyBoundaries) != 0);
    SBUInteger runEnd = runStart;
    SBUInteger paragraphIndex;

    paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, runStart);

    while (runEnd < rangeEnd) {
        TextParagraphRef paragraph;
        SBUInteger paragraphEnd;
        SBUInteger scanEnd;

        paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);
        paragraphEnd = paragraph->index + paragraph->length;
        scanEnd = (paragraphEnd < rangeEnd ? paragraphEnd : rangeEnd);

        if (checksProperties) {
            runEnd = FindPropertyChange(paragraph, runEnd, scanEnd, boundaries, runLevel,
                runScript);
        } else {
            runEnd = scanEnd;
        }

        if (runEnd < scanEnd || endsWithParagraph) {
            break;
        }

        paragraphIndex += 1;
    }

    return runEnd;
}

/**
 * Reports the visual runs of a part of a paragraph as a line of its own.
 */
static SBBoolean EnumerateParagraphRuns(SBTextRef text, TextParagraphRef paragraph,
    SBUInteger startIndex, SBUInteger endIndex, SBTextVisualRunFunc visualRunFunc,
    void *visualRunInfo)
{
    SBParagraphRef bidiParagraph = paragraph->bidiParagraph;
    const SBLevel *levels = &bidiParagraph->fixedLevels[startIndex - paragraph->index];
    SBLevel baseLevel = bidiParagraph->baseLevel;
    SBStringEncoding encoding = bidiParagraph->stringEncoding;
    SBUInteger lineLength = endIndex - startIndex;
    SBBoolean shouldContinue = SBFalse;
    const SBBidiType *bidiTypes;
    SBLineRef bidiLine;

    bidiTypes = BidiTypesBufferGetPtr((BidiTypesBufferRef)&text->bidiTypes, startIndex);
    bidiLine = SBLineCreate(bidiTypes, levels, baseLevel, encoding, startIndex, lineLength);

    if (bidiLine) {
        SBUInteger runCount = bidiLine->runCount;
        SBUInteger runIndex;

        shouldContinue = SBTrue;

        for (runIndex = 0; runIndex < runCount; runIndex++) {
            shouldContinue = visualRunFunc(&bidiLine->fixedRuns[runIndex], visualRunInfo);

            if (!shouldContinue) {
                break;
            }
        }

        SBLineRelease(bidiLine);
    }

    return shouldContinue;
}

/**
 * Reports the visual runs of a range, visiting its paragraphs in the direction of the first one.
 */
static void EnumerateRangeRuns(SBTextRef text, SBUInteger startIndex, SBUInteger endIndex,
    SBTextVisualRunFunc visualRunFunc, void *visualRunInfo)
{
    TextAnalysisRef analysis = (TextAnalysisRef)&text->analysis;
    SBUInteger paragraphIndex;
    TextParagraphRef paragraph;
    SBBoolean isForward;

    paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, startIndex);
    paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);
    isForward = ((paragraph->bidiParagraph->baseLevel & 1) == 0);

    if (!isForward) {
        paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, endIndex - 1);
    }

    while (startIndex < endIndex) {
        SBUInteger partStart;
        SBUInteger partEnd;
        SBBoolean shouldContinue;

        paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);
        partStart = (paragraph->index > startIndex ? paragraph->index : startIndex);
        partEnd = paragraph->index + paragraph->length;
        partEnd = (partEnd < endIndex ? partEnd : endIndex);

        shouldContinue = EnumerateParagraphRuns(text, paragraph, partStart, partEnd, visualRunFunc,
            visualRunInfo);

        if (!shouldContinue) {
            break;
        }

        if (isForward) {
            startIndex = partEnd;
            paragraphIndex += 1;
        } else {
            endIndex = partStart;
            paragraphIndex -= 1;
        }
    }
}

static void FinalizeMutableText(ObjectRef object)
{
    SBMutableTextRef text = object;

    AttributeManagerFinalize(&text->attributeManager);
    TextAnalysisFinalize(&text->analysis);
    BidiTypesBufferFinalize(&text->bidiTypes);
    TextBufferFinalize(&text->buffer);

    if (text->attributeRegistry) {
        SBAttributeRegistryRelease(text->attributeRegistry);
    }
}

/**
 * Analyzes the edited text at once, unless it is in a batch of edits.
 */
static void AnalyzeIfNotEditing(SBMutableTextRef text)
{
    if (!text->isEditing) {
        TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
    }
}

/**
 * Checks a range of code units to edit, which may be empty at the end of the text.
 */
static SBBoolean IsEditRangeValid(SBTextRef text, SBUInteger offset, SBUInteger length)
{
    SBUInteger endIndex = offset + length;

    return (offset <= endIndex && endIndex <= text->buffer.codeUnits.count);
}

/**
 * Fills a list with the attributes of a code unit, along with the defaults of those that are not
 * set if `defaultList` is given, and reports the range of the stored entry holding it.
 */
static void GetCodeUnitAttributes(SBTextRef text, SBUInteger index,
    const SBAttributeFilter *attributeFilter, SBAttributeListRef defaultList,
    SBAttributeListRef attributeList, SBUInteger *rangeOffset, SBUInteger *rangeLength)
{
    SBAttributeRegistryRef registry = text->attributeRegistry;
    SBUInteger startIndex = 0;
    SBUInteger endIndex = text->buffer.codeUnits.count;

    /* The index MUST be valid and the filter MUST NOT combine an attribute ID with a group. */
    SBAssert(index < text->buffer.codeUnits.count && SBAttributeFilterIsValid(attributeFilter));

    if (registry) {
        AttributeManagerRef manager = (AttributeManagerRef)&text->attributeManager;
        AttributeDictionary attributeDictionary;
        AttributeEntry *attributeEntry;

        /* Bind the list to the registry of the text, then fill it through a dictionary */
        SBAttributeListBindRegistry(attributeList, registry);
        AttributeDictionaryInitializeWithList(&attributeDictionary, attributeList);

        /* The attributes stay the same over the stored entry holding the code unit */
        attributeEntry = AttributeManagerFindEntry(manager, index, NULL, &endIndex);
        startIndex = attributeEntry->index;
        AttributeDictionaryFilterWithDefaults(&attributeEntry->attributes, attributeFilter,
            defaultList, &attributeDictionary);

        AttributeDictionaryFinalize(&attributeDictionary);
    } else {
        SBAttributeListClear(attributeList);
    }

    SetReportedRange(startIndex, endIndex, rangeOffset, rangeLength);
}

SB_INTERNAL SBMutableTextRef SBTextCreateMutableWithParameters(SBStringEncoding encoding,
    SBAttributeRegistryRef attributeRegistry, SBAttributeListRef defaultAttributes,
    SBLevel baseLevel, const SBParagraphUserInfoProtocol *userInfoProtocol, void *userInfoContext)
{
    const SBUInteger size = sizeof(SBText);
    void *pointer = NULL;
    SBMutableTextRef text;

    text = ObjectCreate(&size, 1, &pointer, FinalizeMutableText);

    if (text) {
        if (attributeRegistry) {
            attributeRegistry = SBAttributeRegistryRetain(attributeRegistry);
        }

        text->isMutable = SBTrue;
        text->isEditing = SBFalse;
        text->attributeRegistry = attributeRegistry;

        TextBufferInitialize(&text->buffer, encoding);
        BidiTypesBufferInitialize(&text->bidiTypes);
        TextAnalysisInitialize(&text->analysis, text, baseLevel, userInfoProtocol, userInfoContext);
        AttributeManagerInitialize(&text->attributeManager, &text->analysis, attributeRegistry,
            defaultAttributes);
    }

    return text;
}

/* =========================================================================
 * Text Implementation
 * ========================================================================= */

SBTextRef SBTextCreate(const void *string, SBUInteger length, SBStringEncoding encoding,
    SBTextConfigRef config)
{
    SBMutableTextRef text = SBTextCreateMutable(encoding, config);

    if (text) {
        SBTextAppendCodeUnits(text, string, length);
        text->isMutable = SBFalse;
    }

    return text;
}

SBTextRef SBTextCreateCopy(SBTextRef text)
{
    SBMutableTextRef textCopy = SBTextCreateMutableCopy(text);

    if (textCopy) {
        textCopy->isMutable = SBFalse;
    }

    return textCopy;
}

SBTextRef SBTextRetain(SBTextRef text)
{
    return ObjectRetain((ObjectRef)text);
}

void SBTextRelease(SBTextRef text)
{
    ObjectRelease((ObjectRef)text);
}

SBStringEncoding SBTextGetEncoding(SBTextRef text)
{
    return text->buffer.encoding;
}

SBUInteger SBTextGetCodeUnitCount(SBTextRef text)
{
    return TextBufferGetLength((TextBufferRef)&text->buffer);
}

SBAttributeRegistryRef SBTextGetAttributeRegistry(SBTextRef text)
{
    return text->attributeRegistry;
}

const void *SBTextGetCodeUnitsPtr(SBTextRef text)
{
    return text->buffer.codeUnits.data;
}

const SBBidiType *SBTextGetBidiTypesPtr(SBTextRef text)
{
    return text->bidiTypes.bidiTypes.items;
}

void SBTextGetCodeUnits(SBTextRef text, SBUInteger offset, SBUInteger length, void *buffer)
{
    SBBoolean isRangeValid = SBUIntegerVerifyRange(text->buffer.codeUnits.count, offset, length);

    /* The range MUST be valid. */
    SBAssert(isRangeValid);

    TextBufferGetCodeUnits((TextBufferRef)&text->buffer, offset, length, buffer);
}

void SBTextGetBidiTypes(SBTextRef text, SBUInteger offset, SBUInteger length, SBBidiType *buffer)
{
    SBBoolean isRangeValid = SBUIntegerVerifyRange(text->buffer.codeUnits.count, offset, length);

    /* The range MUST be valid. */
    SBAssert(isRangeValid);

    BidiTypesBufferGetBidiTypes((BidiTypesBufferRef)&text->bidiTypes, offset, length, buffer);
}

void SBTextGetResolvedLevels(SBTextRef text, SBUInteger offset, SBUInteger length, SBLevel *buffer)
{
    SBBoolean isRangeValid = SBUIntegerVerifyRange(text->buffer.codeUnits.count, offset, length);

    /* The range MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(isRangeValid && !text->isEditing);

    TextAnalysisGetResolvedLevels((TextAnalysisRef)&text->analysis, offset, length, buffer);
}

void SBTextGetScripts(SBTextRef text, SBUInteger offset, SBUInteger length, SBScript *buffer)
{
    SBBoolean isRangeValid = SBUIntegerVerifyRange(text->buffer.codeUnits.count, offset, length);

    /* The range MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(isRangeValid && !text->isEditing);

    TextAnalysisGetScripts((TextAnalysisRef)&text->analysis, offset, length, buffer);
}

SBUInt32 SBTextGetCodeUnitAtIndex(SBTextRef text, SBUInteger index)
{
    const void *codeUnits = text->buffer.codeUnits.data;
    SBUInt32 codeUnit = 0;

    /* The index MUST be valid. */
    SBAssert(index < text->buffer.codeUnits.count);

    switch (text->buffer.encoding) {
    case SBStringEncodingUTF8:
        codeUnit = ((const SBUInt8 *)codeUnits)[index];
        break;

    case SBStringEncodingUTF16:
        codeUnit = ((const SBUInt16 *)codeUnits)[index];
        break;

    case SBStringEncodingUTF32:
        codeUnit = ((const SBUInt32 *)codeUnits)[index];
        break;

    default:
        break;
    }

    return codeUnit;
}

SBBidiType SBTextGetBidiTypeAtIndex(SBTextRef text, SBUInteger index)
{
    /* The index MUST be valid. */
    SBAssert(index < text->buffer.codeUnits.count);

    return text->bidiTypes.bidiTypes.items[index];
}

void SBTextGetParagraphInfo(SBTextRef text, SBUInteger index, SBParagraphInfo *paragraphInfo)
{
    /* The index MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(index < text->buffer.codeUnits.count && !text->isEditing);

    TextAnalysisGetCodeUnitParagraphInfo((TextAnalysisRef)&text->analysis, index, paragraphInfo);
}

SBBoolean SBTextIsEqual(SBTextRef text, SBTextRef otherText)
{
    SBBoolean isEqual = (text == otherText);

    /*
     * The bidi types and the analysis follow from the code units and the base level, so they need
     * no comparison of their own.
     */
    if (!isEqual && text->analysis.baseLevel == otherText->analysis.baseLevel
            && text->attributeRegistry == otherText->attributeRegistry
            && TextBufferIsEqual(&text->buffer, &otherText->buffer)) {
        isEqual = AttributeManagerIsEqual(&text->attributeManager, &otherText->attributeManager);
    }

    return isEqual;
}

SBUInteger SBTextGetRunInfo(SBTextRef text, SBUInteger index, SBUInteger maxLength,
    SBTextRunBoundary boundaries, const SBAttributeFilter *attributeFilter, SBLevel *resolvedLevel,
    SBScript *script, SBAttributeListRef attributeList)
{
    const SBTextRunBoundary analysisBoundaries = SBTextRunBoundaryParagraph
                                               | SBTextRunBoundaryLevel
                                               | SBTextRunBoundaryScript;
    const SBTextRunBoundary propertyBoundaries = SBTextRunBoundaryLevel
                                               | SBTextRunBoundaryScript;
    SBUInteger textLength = text->buffer.codeUnits.count;
    SBBoolean isEditing = text->isEditing;
    SBUInteger runLength = 0;

    /*
     * The index MUST be valid, the length MUST NOT be zero, the filter MUST NOT combine an
     * attribute ID with a group, and levels and scripts MUST NOT end a run in a batch of edits.
     */
    SBAssert(index < textLength && maxLength > 0 && SBAttributeFilterIsValid(attributeFilter)
        && !(isEditing && (boundaries & propertyBoundaries)));

    if (index < textLength) {
        SBUInteger rangeEnd = index + maxLength;
        SBLevel runLevel = SBLevelInvalid;
        SBScript runScript = SBScriptNil;

        /* Levels and scripts are only resolved when the batch of edits ends */
        if (isEditing) {
            boundaries &= SBTextRunBoundaryParagraph | SBTextRunBoundaryAttribute;
        }
        if (maxLength > textLength - index) {
            rangeEnd = textLength;
        }

        rangeEnd = GetAttributeRunEnd(text, index, rangeEnd, boundaries, attributeFilter,
            attributeList);

        if (!isEditing) {
            runLevel = SBTextGetResolvedLevelAtIndex(text, index);
            runScript = SBTextGetScriptAtIndex(text, index);
        }
        if (boundaries & analysisBoundaries) {
            rangeEnd = GetAnalysisRunEnd(text, index, rangeEnd, boundaries, runLevel, runScript);
        }

        if (resolvedLevel) {
            *resolvedLevel = runLevel;
        }
        if (script) {
            *script = runScript;
        }

        runLength = rangeEnd - index;
    }

    return runLength;
}

SBLevel SBTextGetResolvedLevelAtIndex(SBTextRef text, SBUInteger index)
{
    TextParagraphRef paragraph;

    /* The index MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(index < text->buffer.codeUnits.count && !text->isEditing);

    paragraph = GetCodeUnitParagraph(text, index);

    return paragraph->bidiParagraph->fixedLevels[index - paragraph->index];
}

SBScript SBTextGetScriptAtIndex(SBTextRef text, SBUInteger index)
{
    TextParagraphRef paragraph;

    /* The index MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(index < text->buffer.codeUnits.count && !text->isEditing);

    paragraph = GetCodeUnitParagraph(text, index);

    return paragraph->scripts.items[index - paragraph->index];
}

const void *SBTextGetAttributeAtIndex(SBTextRef text, SBUInteger index, SBAttributeID attributeID,
    SBUInteger *rangeOffset, SBUInteger *rangeLength)
{
    SBUInteger startIndex = 0;
    SBUInteger endIndex = text->buffer.codeUnits.count;
    const void *attributeValue = NULL;

    /* The index MUST be valid. */
    SBAssert(index < text->buffer.codeUnits.count);

    if (text->attributeRegistry) {
        AttributeManagerRef manager = (AttributeManagerRef)&text->attributeManager;
        AttributeEntry *attributeEntry;

        /* The value stays the same over the stored entry holding the code unit */
        attributeEntry = AttributeManagerFindEntry(manager, index, NULL, &endIndex);
        startIndex = attributeEntry->index;
        attributeValue = AttributeDictionaryFindValue(&attributeEntry->attributes, attributeID);

        if (!attributeValue && manager->defaultAttributes) {
            attributeValue = SBAttributeListGetValue(manager->defaultAttributes, attributeID);
        }
    }

    SetReportedRange(startIndex, endIndex, rangeOffset, rangeLength);

    return attributeValue;
}

void SBTextGetEffectiveAttributes(SBTextRef text, SBUInteger index,
    const SBAttributeFilter *attributeFilter, SBAttributeListRef attributeList,
    SBUInteger *rangeOffset, SBUInteger *rangeLength)
{
    GetCodeUnitAttributes(text, index, attributeFilter, text->attributeManager.defaultAttributes,
        attributeList, rangeOffset, rangeLength);
}

void SBTextGetExplicitAttributes(SBTextRef text, SBUInteger index,
    const SBAttributeFilter *attributeFilter, SBAttributeListRef attributeList,
    SBUInteger *rangeOffset, SBUInteger *rangeLength)
{
    GetCodeUnitAttributes(text, index, attributeFilter, NULL, attributeList, rangeOffset,
        rangeLength);
}

void SBTextGetDefaultAttributes(SBTextRef text, const SBAttributeFilter *attributeFilter,
    SBAttributeListRef attributeList)
{
    SBAttributeRegistryRef registry = text->attributeRegistry;
    SBAttributeListRef defaultList = text->attributeManager.defaultAttributes;

    /* The filter MUST NOT combine an attribute ID with a group. */
    SBAssert(SBAttributeFilterIsValid(attributeFilter));

    if (registry) {
        SBAttributeListBindRegistry(attributeList, registry);
    }

    if (defaultList) {
        AttributeDictionary defaultDictionary;
        AttributeDictionary attributeDictionary;

        AttributeDictionaryInitializeWithList(&defaultDictionary, defaultList);
        AttributeDictionaryInitializeWithList(&attributeDictionary, attributeList);

        AttributeDictionaryFilter(&defaultDictionary, attributeFilter, &attributeDictionary);

        AttributeDictionaryFinalize(&defaultDictionary);
        AttributeDictionaryFinalize(&attributeDictionary);
    } else {
        SBAttributeListClear(attributeList);
    }
}

void SBTextEnumerateVisualRuns(SBTextRef text, SBUInteger lineOffset, SBUInteger lineLength,
    SBTextVisualRunFunc func, void *info)
{
    SBUInteger textLength = text->buffer.codeUnits.count;

    /* The range MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(lineOffset <= textLength && lineLength <= textLength - lineOffset
        && !text->isEditing);

    if (lineOffset < textLength && lineLength > 0) {
        SBUInteger lineEnd = lineOffset + lineLength;

        if (lineLength > textLength - lineOffset) {
            lineEnd = textLength;
        }

        EnumerateRangeRuns(text, lineOffset, lineEnd, func, info);
    }
}

/* =========================================================================
 * Mutable Text Implementation
 * ========================================================================= */

SBMutableTextRef SBTextCreateMutable(SBStringEncoding encoding, SBTextConfigRef config)
{
    SBMutableTextRef text;

    if (config) {
        text = SBTextCreateMutableWithParameters(encoding, config->attributeRegistry,
            config->defaultAttributes, config->baseLevel, &config->userInfoProtocol,
            config->userInfoContext);
    } else {
        text = SBTextCreateMutableWithParameters(encoding, NULL, NULL, SBLevelDefaultLTR, NULL,
            NULL);
    }

    return text;
}

SBMutableTextRef SBTextCreateMutableCopy(SBTextRef text)
{
    const TextAnalysis *analysis = &text->analysis;
    SBMutableTextRef textCopy;

    textCopy = SBTextCreateMutableWithParameters(text->buffer.encoding, text->attributeRegistry,
        text->attributeManager.defaultAttributes, analysis->baseLevel, &analysis->userInfoProtocol,
        analysis->userInfoContext);

    if (textCopy) {
        TextBufferCopyCodeUnits(&textCopy->buffer, &text->buffer);
        BidiTypesBufferCopyBidiTypes(&textCopy->bidiTypes, &text->bidiTypes);
        TextAnalysisCopyParagraphs(&textCopy->analysis, analysis);
        AttributeManagerCopyAttributes(&textCopy->attributeManager, &text->attributeManager);

        /* The analysis comes last, as its provider of user infos may query the attributes */
        TextAnalysisFlush(&textCopy->analysis, &textCopy->buffer, &textCopy->bidiTypes);
    }

    return textCopy;
}

void SBTextBeginEditing(SBMutableTextRef text)
{
    /* The text MUST be mutable. */
    SBAssert(text->isMutable);

    if (text->isMutable) {
        text->isEditing = SBTrue;
        TextAnalysisSetUserInfoDeferred(&text->analysis, SBTrue);
    }
}

void SBTextEndEditing(SBMutableTextRef text)
{
    /* The text MUST be mutable. */
    SBAssert(text->isMutable);

    /* The batch ends before the analysis, so that the provider of user infos can query the text */
    if (text->isMutable) {
        text->isEditing = SBFalse;
        TextAnalysisSetUserInfoDeferred(&text->analysis, SBFalse);
        TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
    }
}

void SBTextSetCodeUnits(SBMutableTextRef text, const void *codeUnits, SBUInteger codeUnitCount)
{
    TextAnalysisRef analysis = &text->analysis;
    TextBufferRef textBuffer = &text->buffer;
    BidiTypesBufferRef bidiTypesBuffer = &text->bidiTypes;
    SBUInteger oldLength = textBuffer->codeUnits.count;

    /* The text MUST be mutable. */
    SBAssert(text->isMutable);

    if (text->isMutable && (oldLength > 0 || codeUnitCount > 0)) {
        TextBufferReplaceCodeUnits(textBuffer, 0, oldLength, codeUnits, codeUnitCount);
        BidiTypesBufferReplaceRange(bidiTypesBuffer, textBuffer, 0, oldLength, codeUnitCount);
        TextAnalysisReplaceRange(analysis, textBuffer, bidiTypesBuffer, 0, oldLength,
            codeUnitCount);

        /* The new code units take none of the attributes of the old ones */
        AttributeManagerDeleteRange(&text->attributeManager, 0, oldLength);
        AttributeManagerInsertRange(&text->attributeManager, 0, codeUnitCount);

        AnalyzeIfNotEditing(text);
    }
}

void SBTextAppendCodeUnits(SBMutableTextRef text, const void *codeUnits, SBUInteger codeUnitCount)
{
    SBTextInsertCodeUnits(text, text->buffer.codeUnits.count, codeUnits, codeUnitCount);
}

void SBTextInsertCodeUnits(SBMutableTextRef text, SBUInteger index, const void *codeUnits,
    SBUInteger codeUnitCount)
{
    TextAnalysisRef analysis = &text->analysis;
    TextBufferRef textBuffer = &text->buffer;
    BidiTypesBufferRef bidiTypesBuffer = &text->bidiTypes;

    /* The text MUST be mutable and the index MUST be valid. */
    SBAssert(text->isMutable && index <= textBuffer->codeUnits.count);

    if (text->isMutable && codeUnitCount > 0) {
        TextBufferInsertCodeUnits(textBuffer, index, codeUnits, codeUnitCount);
        BidiTypesBufferInsertRange(bidiTypesBuffer, textBuffer, index, codeUnitCount);
        TextAnalysisInsertRange(analysis, textBuffer, bidiTypesBuffer, index, codeUnitCount);
        AttributeManagerInsertRange(&text->attributeManager, index, codeUnitCount);

        AnalyzeIfNotEditing(text);
    }
}

void SBTextDeleteCodeUnits(SBMutableTextRef text, SBUInteger offset, SBUInteger length)
{
    TextAnalysisRef analysis = &text->analysis;
    TextBufferRef textBuffer = &text->buffer;
    BidiTypesBufferRef bidiTypesBuffer = &text->bidiTypes;
    SBBoolean isRangeValid = IsEditRangeValid(text, offset, length);

    /* The text MUST be mutable and the range MUST be valid. */
    SBAssert(text->isMutable && isRangeValid);

    if (text->isMutable && length > 0) {
        TextBufferDeleteCodeUnits(textBuffer, offset, length);
        BidiTypesBufferDeleteRange(bidiTypesBuffer, textBuffer, offset, length);
        TextAnalysisDeleteRange(analysis, textBuffer, bidiTypesBuffer, offset, length);
        AttributeManagerDeleteRange(&text->attributeManager, offset, length);

        AnalyzeIfNotEditing(text);
    }
}

void SBTextReplaceCodeUnits(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    const void *codeUnits, SBUInteger codeUnitCount)
{
    TextAnalysisRef analysis = &text->analysis;
    TextBufferRef textBuffer = &text->buffer;
    BidiTypesBufferRef bidiTypesBuffer = &text->bidiTypes;
    SBBoolean isRangeValid = IsEditRangeValid(text, offset, length);

    /* The text MUST be mutable and the range MUST be valid. */
    SBAssert(text->isMutable && isRangeValid);

    if (text->isMutable && (length > 0 || codeUnitCount > 0)) {
        TextBufferReplaceCodeUnits(textBuffer, offset, length, codeUnits, codeUnitCount);
        BidiTypesBufferReplaceRange(bidiTypesBuffer, textBuffer, offset, length, codeUnitCount);
        TextAnalysisReplaceRange(analysis, textBuffer, bidiTypesBuffer, offset, length,
            codeUnitCount);
        AttributeManagerReplaceRange(&text->attributeManager, offset, length, codeUnitCount);

        AnalyzeIfNotEditing(text);
    }
}

void SBTextSetAttribute(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    SBAttributeID attributeID, const void *attributeValue)
{
    SBBoolean isRangeValid = IsEditRangeValid(text, offset, length);

    /* The text MUST be mutable and the range MUST be valid. */
    SBAssert(text->isMutable && isRangeValid);

    if (text->isMutable && length > 0) {
        AttributeManagerSetAttribute(&text->attributeManager, offset, length, attributeID,
            attributeValue);
    }
}

void SBTextRemoveAttribute(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    SBAttributeID attributeID)
{
    SBBoolean isRangeValid = IsEditRangeValid(text, offset, length);

    /* The text MUST be mutable and the range MUST be valid. */
    SBAssert(text->isMutable && isRangeValid);

    if (text->isMutable && length > 0) {
        AttributeManagerRemoveAttribute(&text->attributeManager, offset, length, attributeID);
    }
}

#endif
