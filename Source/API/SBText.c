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
#include <API/SBTextConfig.h>
#include <API/SBTextIterators.h>
#include <Core/Object.h>
#include <Text/AttributeManager.h>
#include <Text/BidiTypesBuffer.h>
#include <Text/TextAnalysis.h>
#include <Text/TextBuffer.h>

#include "SBText.h"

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
    SBMutableTextRef copy = SBTextCreateMutableCopy(text);

    if (copy) {
        copy->isMutable = SBFalse;
    }

    return copy;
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

void SBTextGetResolvedLevels(SBTextRef text, SBUInteger offset, SBUInteger length,
    SBLevel *buffer)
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
    SBBoolean isValidIndex = index < text->buffer.codeUnits.count;

    /* The index MUST be valid and the text MUST NOT be in a batch of edits. */
    SBAssert(isValidIndex && !text->isEditing);

    TextAnalysisGetCodeUnitParagraphInfo((TextAnalysisRef)&text->analysis, index, paragraphInfo);
}

SBParagraphIteratorRef SBTextCreateParagraphIterator(SBTextRef text)
{
    return SBParagraphIteratorCreate(text);
}

SBLogicalRunIteratorRef SBTextCreateLogicalRunIterator(SBTextRef text)
{
    return SBLogicalRunIteratorCreate(text);
}

SBScriptRunIteratorRef SBTextCreateScriptRunIterator(SBTextRef text)
{
    return SBScriptRunIteratorCreate(text);
}

/**
 * Resolves a filter into the group and scope used by the collection filtering routines, treating
 * `NULL` as every group and every scope.
 */
static void GetCollectionFilterParams(const SBAttributeFilter *filter,
    SBAttributeGroup *filterGroup, SBAttributeScope *filterScope)
{
    if (filter) {
        *filterGroup = filter->group;
        *filterScope = filter->scope;
    } else {
        *filterGroup = SBAttributeGroupNone;
        *filterScope = SBAttributeScopeAny;
    }
}

/**
 * Reports a range through optional out-parameters, as an offset and a length.
 */
static void SetEffectiveRange(SBUInteger rangeStart, SBUInteger rangeEnd,
    SBUInteger *effectiveOffset, SBUInteger *effectiveLength)
{
    if (effectiveOffset) {
        *effectiveOffset = rangeStart;
    }
    if (effectiveLength) {
        *effectiveLength = rangeEnd - rangeStart;
    }
}

void SBTextGetAttributes(SBTextRef text, SBUInteger index,
    const SBAttributeFilter *attributeFilter, SBAttributeListRef attributeList,
    SBUInteger *effectiveOffset, SBUInteger *effectiveLength)
{
    SBAttributeRegistryRef registry = text->attributeRegistry;
    SBUInteger textLength = SBTextGetCodeUnitCount(text);
    SBUInteger rangeStart = 0;
    SBUInteger rangeEnd = textLength;

    /* The index MUST be valid and the filter MUST NOT combine an attribute ID with a group. */
    SBAssert(index < textLength && SBAttributeFilterIsValid(attributeFilter));

    if (registry) {
        AttributeManagerRef manager = (AttributeManagerRef)&text->attributeManager;
        AttributeDictionary dictionary;
        AttributeEntry *entry;

        /* Bind the list to the registry of the text, then fill it through a dictionary */
        SBAttributeListBindRegistry(attributeList, registry);
        AttributeDictionaryInitializeWithList(&dictionary, attributeList);

        /* The attributes stay the same over the stored entry holding the code unit */
        entry = AttributeManagerFindEntry(manager, index, NULL, &rangeEnd);
        rangeStart = entry->index;

        if (attributeFilter && attributeFilter->attributeID != SBAttributeIDNone) {
            SBAttributeID attributeID = attributeFilter->attributeID;
            const void *value;

            AttributeDictionaryClear(&dictionary);

            value = AttributeDictionaryFindValue(entry->attributes, attributeID);
            if (value) {
                AttributeDictionaryPut(&dictionary, attributeID, value, NULL);
            }
        } else {
            SBAttributeGroup filterGroup;
            SBAttributeScope filterScope;

            GetCollectionFilterParams(attributeFilter, &filterGroup, &filterScope);
            AttributeDictionaryFilter(entry->attributes, filterScope, filterGroup, &dictionary);
        }

        AttributeDictionaryFinalize(&dictionary);
    } else {
        SBAttributeListClear(attributeList);
    }

    SetEffectiveRange(rangeStart, rangeEnd, effectiveOffset, effectiveLength);
}

SBUniformRunIteratorRef SBTextCreateUniformRunIterator(SBTextRef text)
{
    return SBUniformRunIteratorCreate(text);
}

SBVisualRunIteratorRef SBTextCreateVisualRunIterator(SBTextRef text,
    SBUInteger index, SBUInteger length)
{
    SBVisualRunIteratorRef iterator = SBVisualRunIteratorCreate(text);

    if (iterator) {
        SBVisualRunIteratorReset(iterator, index, length);
    }

    return iterator;
}

/* =========================================================================
 * Mutable Text Implementation
 * ========================================================================= */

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

SB_INTERNAL SBMutableTextRef SBTextCreateMutableWithParameters(SBStringEncoding encoding,
    SBAttributeRegistryRef attributeRegistry, SBLevel baseLevel,
    const SBParagraphUserInfoProtocol *userInfoProtocol, void *userInfoContext)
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
        TextAnalysisInitialize(&text->analysis, text, baseLevel, userInfoProtocol,
            userInfoContext);
        AttributeManagerInitialize(&text->attributeManager, &text->analysis, attributeRegistry);
    }

    return text;
}

SBMutableTextRef SBTextCreateMutable(SBStringEncoding encoding, SBTextConfigRef config)
{
    SBMutableTextRef text;

    if (config) {
        text = SBTextCreateMutableWithParameters(encoding, config->attributeRegistry,
            config->baseLevel, &config->userInfoProtocol, config->userInfoContext);
    } else {
        text = SBTextCreateMutableWithParameters(encoding, NULL, SBLevelDefaultLTR, NULL, NULL);
    }

    if (text) {
        /* TODO: Apply default attributes */
    }

    return text;
}

SBMutableTextRef SBTextCreateMutableCopy(SBTextRef text)
{
    SBMutableTextRef copy = SBTextCreateMutableWithParameters(text->buffer.encoding,
        text->attributeRegistry, text->analysis.baseLevel, &text->analysis.userInfoProtocol,
        text->analysis.userInfoContext);

    if (copy) {
        TextBufferCopyCodeUnits(&copy->buffer, &text->buffer);
        BidiTypesBufferCopyBidiTypes(&copy->bidiTypes, &text->bidiTypes);
        TextAnalysisCopyParagraphs(&copy->analysis, &text->analysis);
        TextAnalysisFlush(&copy->analysis, &copy->buffer, &copy->bidiTypes);

        /* Copy attributes */
        AttributeManagerCopyAttributes(&copy->attributeManager, &text->attributeManager);
    }

    return copy;
}

void SBTextBeginEditing(SBMutableTextRef text)
{
    SBAssert(text->isMutable);

    if (!text->isMutable) {
        return;
    }

    text->isEditing = SBTrue;
    TextAnalysisSetUserInfoDeferred(&text->analysis, SBTrue);
}

void SBTextEndEditing(SBMutableTextRef text)
{
    SBAssert(text->isMutable);

    if (!text->isMutable) {
        return;
    }

    TextAnalysisSetUserInfoDeferred(&text->analysis, SBFalse);
    TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
    text->isEditing = SBFalse;
}

void SBTextSetCodeUnits(SBMutableTextRef text,
    const void *codeUnits, SBUInteger codeUnitCount)
{
    SBAssert(text->isMutable);

    if (!text->isMutable) {
        return;
    }

    SBTextReplaceCodeUnits(text, 0, text->buffer.codeUnits.count, codeUnits, codeUnitCount);
}

void SBTextAppendCodeUnits(SBMutableTextRef text,
    const void *codeUnits, SBUInteger codeUnitCount)
{
    SBAssert(text->isMutable);

    if (!text->isMutable) {
        return;
    }

    SBTextInsertCodeUnits(text, text->buffer.codeUnits.count, codeUnits, codeUnitCount);
}

void SBTextInsertCodeUnits(SBMutableTextRef text, SBUInteger index,
    const void *codeUnits, SBUInteger codeUnitCount)
{
    SBAssert(text->isMutable && index <= text->buffer.codeUnits.count);

    if (!text->isMutable) {
        return;
    }

    if (codeUnitCount > 0) {
        /* Splice into the raw code-unit storage */
        TextBufferInsertCodeUnits(&text->buffer, index, codeUnits, codeUnitCount);

        /* Re-derive bidi types immediately; paragraph boundaries need them as input */
        BidiTypesBufferReplaceRange(&text->bidiTypes, &text->buffer, index, 0, codeUnitCount);

        /* Re-derive paragraph boundaries; scripts/levels stay deferred */
        TextAnalysisReplaceRange(&text->analysis, &text->buffer, &text->bidiTypes, index, 0, codeUnitCount);

        /* Reserve attribute manager space */
        AttributeManagerReserveRange(&text->attributeManager, index, codeUnitCount);

        /* Perform immediate analysis if not in batch editing mode */
        if (!text->isEditing) {
            TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
        }
    }
}

void SBTextDeleteCodeUnits(SBMutableTextRef text, SBUInteger offset, SBUInteger length)
{
    SBUInteger rangeEnd = offset + length;
    SBBoolean isRangeValid = (rangeEnd <= text->buffer.codeUnits.count && offset <= rangeEnd);

    SBAssert(text->isMutable && isRangeValid);

    if (!text->isMutable) {
        return;
    }

    if (length > 0) {
        TextBufferDeleteCodeUnits(&text->buffer, offset, length);
        BidiTypesBufferReplaceRange(&text->bidiTypes, &text->buffer, offset, length, 0);
        TextAnalysisReplaceRange(&text->analysis, &text->buffer, &text->bidiTypes, offset, length, 0);
        AttributeManagerRemoveRange(&text->attributeManager, offset, length);

        if (!text->isEditing) {
            /* Perform immediate analysis if not in batch editing mode */
            TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
        }
    }
}

void SBTextReplaceCodeUnits(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    const void *codeUnits, SBUInteger codeUnitCount)
{
    SBUInteger rangeEnd = offset + length;
    SBBoolean isRangeValid = (rangeEnd <= text->buffer.codeUnits.count && offset <= rangeEnd);

    SBAssert(text->isMutable && isRangeValid);

    if (!text->isMutable) {
        return;
    }

    if (length > 0 || codeUnitCount > 0) {
        TextBufferReplaceCodeUnits(&text->buffer, offset, length, codeUnits, codeUnitCount);
        BidiTypesBufferReplaceRange(&text->bidiTypes, &text->buffer, offset, length, codeUnitCount);
        TextAnalysisReplaceRange(&text->analysis, &text->buffer, &text->bidiTypes, offset, length, codeUnitCount);
        AttributeManagerReplaceRange(&text->attributeManager, offset, length, codeUnitCount);

        if (!text->isEditing) {
            /* Perform immediate analysis if not in batch editing mode */
            TextAnalysisFlush(&text->analysis, &text->buffer, &text->bidiTypes);
        }
    }
}

void SBTextSetAttribute(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    SBAttributeID attributeID, const void *attributeValue)
{
    SBUInteger rangeEnd = offset + length;
    SBBoolean isRangeValid = (rangeEnd <= text->buffer.codeUnits.count && offset <= rangeEnd);

    SBAssert(text->isMutable && isRangeValid);

    if (!text->isMutable) {
        return;
    }

    if (length > 0) {
        AttributeManagerSetAttribute(&text->attributeManager,
            offset, length, attributeID, attributeValue);
    }
}

void SBTextRemoveAttribute(SBMutableTextRef text, SBUInteger offset, SBUInteger length,
    SBAttributeID attributeID)
{
    SBUInteger rangeEnd = offset + length;
    SBBoolean isRangeValid = (rangeEnd <= text->buffer.codeUnits.count && offset <= rangeEnd);

    SBAssert(text->isMutable && isRangeValid);

    if (!text->isMutable) {
        return;
    }

    if (length > 0) {
        AttributeManagerRemoveAttribute(&text->attributeManager, offset, length, attributeID);
    }
}

#endif
