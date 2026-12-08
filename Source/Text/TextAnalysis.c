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

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <stddef.h>
#include <string.h>

#include <SheenBidi/SBCodepointSequence.h>
#include <SheenBidi/SBParagraph.h>
#include <SheenBidi/SBScriptLocator.h>

#include <API/SBCodepointSequence.h>
#include <API/SBParagraph.h>
#include <API/SBScriptLocator.h>
#include <Core/List.h>
#include <Text/BidiTypesBuffer.h>
#include <Text/TextBuffer.h>

#include "TextAnalysis.h"

/* =========================================================================
 * Text Paragraph Implementation
 * ========================================================================= */

static void InitializeTextParagraph(TextParagraphRef paragraph, SBUInteger index, SBUInteger length)
{
    paragraph->index = index;
    paragraph->length = length;
    paragraph->needsReanalysis = SBTrue;
    paragraph->bidiParagraph = NULL;
    paragraph->userInfo = NULL;

    ListInitialize(&paragraph->scripts, sizeof(SBScript));
}

static void ReleaseParagraphUserInfo(TextAnalysisRef analysis, TextParagraphRef paragraph)
{
    SBParagraphUserInfoReleaseFunc releaseFunc = analysis->userInfoProtocol.release;

    if (paragraph->userInfo && releaseFunc) {
        releaseFunc(paragraph->userInfo);
    }

    paragraph->userInfo = NULL;
}

static void FinalizeTextParagraph(TextAnalysisRef analysis, TextParagraphRef paragraph)
{
    if (paragraph->bidiParagraph) {
        SBParagraphRelease(paragraph->bidiParagraph);
    }

    ReleaseParagraphUserInfo(analysis, paragraph);
    ListFinalize(&paragraph->scripts);
}

static void RemoveTextParagraphs(TextAnalysisRef analysis, SBUInteger startIndex,
    SBUInteger paragraphCount)
{
    SBUInteger endIndex = startIndex + paragraphCount;
    SBUInteger paragraphIndex;

    for (paragraphIndex = startIndex; paragraphIndex < endIndex; paragraphIndex++) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

        FinalizeTextParagraph(analysis, paragraph);
    }

    ListRemoveRange(&analysis->paragraphs, startIndex, paragraphCount);
}

/*
 * Returns the list index of the paragraph starting at a code unit, or `SBInvalidIndex`.
 */
static SBUInteger GetStartingParagraphIndex(TextAnalysisRef analysis, SBUInteger codeUnitIndex)
{
    SBUInteger startingIndex = SBInvalidIndex;
    SBUInteger paragraphIndex;

    paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, codeUnitIndex);

    if (paragraphIndex != SBInvalidIndex) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

        if (paragraph->index == codeUnitIndex) {
            startingIndex = paragraphIndex;
        }
    }

    return startingIndex;
}

/*
 * Scans paragraph boundaries from a code unit index up to the first one at or after the end of the
 * edit where a paragraph started before the edit too, and returns it along with the list index of
 * that paragraph, or the paragraph count at the end of the text. The code units from there on are
 * the same and decode the same, so the paragraphs after it stay valid. The paragraphs MUST still
 * be as they were before the edit.
 */
static SBUInteger FindRescanEnd(TextAnalysisRef analysis,
    const SBCodepointSequence *codepointSequence, const SBBidiType *bidiTypes,
    SBUInteger scanIndex, SBUInteger editEndIndex, SBUInteger oldLength, SBUInteger newLength,
    SBUInteger *endParagraphIndex)
{
    SBUInteger stringLength = codepointSequence->stringLength;

    *endParagraphIndex = analysis->paragraphs.count;

    while (scanIndex < stringLength) {
        SBUInteger remainingLength = stringLength - scanIndex;
        SBUInteger paragraphLength;

        SBCodepointSequenceGetParagraphBoundary(codepointSequence, bidiTypes, scanIndex,
            remainingLength, &paragraphLength, NULL);

        scanIndex += paragraphLength;

        if (scanIndex >= editEndIndex) {
            SBUInteger oldIndex = scanIndex - newLength + oldLength;
            SBUInteger paragraphIndex = GetStartingParagraphIndex(analysis, oldIndex);

            if (paragraphIndex != SBInvalidIndex) {
                *endParagraphIndex = paragraphIndex;
                break;
            }
        }
    }

    return scanIndex;
}

/*
 * Scans the paragraphs of a range of code units and inserts them at a list index.
 */
static void InsertScannedParagraphs(TextAnalysisRef analysis,
    const SBCodepointSequence *codepointSequence, const SBBidiType *bidiTypes,
    SBUInteger paragraphIndex, SBUInteger scanIndex, SBUInteger endIndex)
{
    while (scanIndex < endIndex) {
        SBUInteger remainingLength = endIndex - scanIndex;
        SBUInteger paragraphLength;
        TextParagraph paragraph;

        SBCodepointSequenceGetParagraphBoundary(codepointSequence, bidiTypes, scanIndex,
            remainingLength, &paragraphLength, NULL);

        InitializeTextParagraph(&paragraph, scanIndex, paragraphLength);
        ListInsert(&analysis->paragraphs, paragraphIndex, &paragraph);

        scanIndex += paragraphLength;
        paragraphIndex += 1;
    }
}

static void ShiftParagraphs(TextAnalysisRef analysis, SBUInteger paragraphIndex,
    SBUInteger oldLength, SBUInteger newLength)
{
    SBUInteger paragraphCount = analysis->paragraphs.count;

    for (; paragraphIndex < paragraphCount; paragraphIndex++) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

        paragraph->index = paragraph->index - oldLength + newLength;
    }
}

/*
 * Rescans the paragraphs that an edit can change, from the one holding the code unit before the
 * edit, as deleting its separator merges it with the edited one, and replaces them at once.
 */
static void UpdateParagraphs(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger oldLength,
    SBUInteger newLength)
{
    SBUInteger precedingIndex = (index > 0 ? index - 1 : 0);
    SBUInteger scanIndex = index;
    SBUInteger editEndIndex = index + newLength;
    SBUInteger startParagraphIndex;
    SBUInteger endParagraphIndex;
    SBUInteger endIndex;
    const SBBidiType *bidiTypes;
    SBCodepointSequence codepointSequence;

    startParagraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, precedingIndex);
    bidiTypes = BidiTypesBufferGetPtr(bidiTypesBuffer, 0);
    TextBufferGetCodepointSequence(textBuffer, &codepointSequence);

    if (startParagraphIndex == SBInvalidIndex) {
        startParagraphIndex = analysis->paragraphs.count;
    } else {
        TextParagraphRef startParagraph = ListGetRef(&analysis->paragraphs, startParagraphIndex);

        scanIndex = startParagraph->index;
    }

    endIndex = FindRescanEnd(analysis, &codepointSequence, bidiTypes, scanIndex, editEndIndex,
        oldLength, newLength, &endParagraphIndex);

    RemoveTextParagraphs(analysis, startParagraphIndex, endParagraphIndex - startParagraphIndex);
    ShiftParagraphs(analysis, startParagraphIndex, oldLength, newLength);
    InsertScannedParagraphs(analysis, &codepointSequence, bidiTypes, startParagraphIndex,
        scanIndex, endIndex);
}

static const void *RetainParagraphUserInfo(TextAnalysisRef analysis, const void *userInfo)
{
    SBParagraphUserInfoRetainFunc retainFunc = analysis->userInfoProtocol.retain;
    const void *retainedInfo = userInfo;

    if (userInfo && retainFunc) {
        retainedInfo = retainFunc(userInfo);
    }

    return retainedInfo;
}

static void ProvideParagraphUserInfo(TextAnalysisRef analysis, TextParagraphRef paragraph)
{
    SBParagraphUserInfoProvideFunc provideFunc = analysis->userInfoProtocol.provide;

    if (!paragraph->userInfo && provideFunc) {
        const void *userInfo = provideFunc(analysis->ownerText, paragraph->index, paragraph->length,
            analysis->userInfoContext);

        paragraph->userInfo = RetainParagraphUserInfo(analysis, userInfo);
    }
}

static void AnalyzeBidiLevels(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, TextParagraphRef paragraph)
{
    const SBBidiType *bidiTypes = BidiTypesBufferGetPtr(bidiTypesBuffer, 0);
    SBCodepointSequence codepointSequence;

    TextBufferGetCodepointSequence(textBuffer, &codepointSequence);

    if (paragraph->bidiParagraph) {
        SBParagraphRelease(paragraph->bidiParagraph);
    }

    paragraph->bidiParagraph = SBParagraphCreateWithCodepointSequence(&codepointSequence, bidiTypes,
        paragraph->index, paragraph->length, analysis->baseLevel);
}

static void AnalyzeScripts(TextAnalysisRef analysis, TextBufferRef textBuffer,
    TextParagraphRef paragraph)
{
    SBScriptLocatorRef scriptLocator = analysis->scriptLocator;
    const SBScriptAgent *scriptAgent = &scriptLocator->agent;
    SBCodepointSequence codepointSequence;

    codepointSequence.stringEncoding = textBuffer->encoding;
    codepointSequence.stringBuffer = TextBufferGetCodeUnitsPtr(textBuffer, paragraph->index);
    codepointSequence.stringLength = paragraph->length;

    ListRemoveAll(&paragraph->scripts);
    ListReserveRange(&paragraph->scripts, 0, paragraph->length);

    SBScriptLocatorLoadCodepoints(scriptLocator, &codepointSequence);

    while (SBScriptLocatorMoveNext(scriptLocator)) {
        SBUInteger runEnd = scriptAgent->offset + scriptAgent->length;
        SBUInteger codeUnitIndex;

        for (codeUnitIndex = scriptAgent->offset; codeUnitIndex < runEnd; codeUnitIndex++) {
            ListSetVal(&paragraph->scripts, codeUnitIndex, scriptAgent->script);
        }
    }
}

/* =========================================================================
 * Lifecycle
 * ========================================================================= */

SB_INTERNAL void TextAnalysisInitialize(TextAnalysisRef analysis, SBTextRef ownerText,
    SBLevel baseLevel, const SBParagraphUserInfoProtocol *userInfoProtocol, void *userInfoContext)
{
    analysis->ownerText = ownerText;
    analysis->baseLevel = baseLevel;
    analysis->scriptLocator = SBScriptLocatorCreate();

    if (userInfoProtocol) {
        analysis->userInfoProtocol = *userInfoProtocol;
    } else {
        analysis->userInfoProtocol.provide = NULL;
        analysis->userInfoProtocol.retain = NULL;
        analysis->userInfoProtocol.release = NULL;
    }

    analysis->userInfoContext = userInfoContext;
    analysis->isUserInfoDeferred = SBFalse;

    ListInitialize(&analysis->paragraphs, sizeof(TextParagraph));
}

SB_INTERNAL void TextAnalysisCopyParagraphs(TextAnalysisRef analysis,
    const TextAnalysis *sourceAnalysis)
{
    SBUInteger paragraphCount = sourceAnalysis->paragraphs.count;
    SBUInteger paragraphIndex;

    RemoveTextParagraphs(analysis, 0, analysis->paragraphs.count);

    for (paragraphIndex = 0; paragraphIndex < paragraphCount; paragraphIndex++) {
        const TextParagraph *sourceParagraph;
        TextParagraph paragraph;

        sourceParagraph = ListGetRef(&sourceAnalysis->paragraphs, paragraphIndex);
        InitializeTextParagraph(&paragraph, sourceParagraph->index, sourceParagraph->length);

        if (!sourceParagraph->needsReanalysis) {
            SBUInteger scriptCount = sourceParagraph->scripts.count;
            SBUInteger byteCount = scriptCount * sizeof(SBScript);

            paragraph.needsReanalysis = SBFalse;
            paragraph.bidiParagraph = SBParagraphRetain(sourceParagraph->bidiParagraph);
            paragraph.userInfo = RetainParagraphUserInfo(analysis, sourceParagraph->userInfo);

            ListReserveRange(&paragraph.scripts, 0, scriptCount);
            memcpy(paragraph.scripts.items, sourceParagraph->scripts.items, byteCount);
        }

        ListAdd(&analysis->paragraphs, &paragraph);
    }
}

SB_INTERNAL void TextAnalysisFinalize(TextAnalysisRef analysis)
{
    RemoveTextParagraphs(analysis, 0, analysis->paragraphs.count);
    ListFinalize(&analysis->paragraphs);

    if (analysis->scriptLocator) {
        SBScriptLocatorRelease(analysis->scriptLocator);
    }
}

/* =========================================================================
 * Queries
 * ========================================================================= */

SB_INTERNAL SBUInteger TextAnalysisGetCodeUnitParagraphIndex(TextAnalysisRef analysis,
    SBUInteger codeUnitIndex)
{
    SBUInteger lowIndex = 0;
    SBUInteger highIndex = analysis->paragraphs.count;
    SBUInteger paragraphIndex = SBInvalidIndex;

    while (lowIndex < highIndex) {
        SBUInteger midIndex = lowIndex + (highIndex - lowIndex) / 2;
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, midIndex);

        if (codeUnitIndex < paragraph->index) {
            highIndex = midIndex;
        } else if (codeUnitIndex >= paragraph->index + paragraph->length) {
            lowIndex = midIndex + 1;
        } else {
            paragraphIndex = midIndex;
            break;
        }
    }

    return paragraphIndex;
}

SB_INTERNAL void TextAnalysisGetScripts(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length, SBScript *outputScripts)
{
    SBUInteger endIndex = index + length;
    SBUInteger paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, index);

    while (index < endIndex) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);
        SBUInteger paragraphEnd;
        SBUInteger copyLength;
        const SBScript *sourceScripts;

        paragraphEnd = paragraph->index + paragraph->length;
        copyLength = (endIndex < paragraphEnd ? endIndex : paragraphEnd) - index;
        sourceScripts = ListGetRef(&paragraph->scripts, index - paragraph->index);

        memcpy(outputScripts, sourceScripts, copyLength * sizeof(SBScript));

        outputScripts += copyLength;
        index += copyLength;
        paragraphIndex += 1;
    }
}

SB_INTERNAL void TextAnalysisGetResolvedLevels(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length, SBLevel *outputLevels)
{
    SBUInteger endIndex = index + length;
    SBUInteger paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, index);

    while (index < endIndex) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);
        SBUInteger paragraphEnd;
        SBUInteger copyLength;
        const SBLevel *sourceLevels;

        paragraphEnd = paragraph->index + paragraph->length;
        copyLength = (endIndex < paragraphEnd ? endIndex : paragraphEnd) - index;
        sourceLevels = &paragraph->bidiParagraph->fixedLevels[index - paragraph->index];

        memcpy(outputLevels, sourceLevels, copyLength * sizeof(SBLevel));

        outputLevels += copyLength;
        index += copyLength;
        paragraphIndex += 1;
    }
}

SB_INTERNAL void TextAnalysisGetCodeUnitParagraphInfo(TextAnalysisRef analysis, SBUInteger index,
    SBParagraphInfo *paragraphInfo)
{
    SBUInteger paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, index);
    TextParagraphRef paragraph;

    paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

    paragraphInfo->offset = paragraph->index;
    paragraphInfo->length = paragraph->length;
    paragraphInfo->baseLevel = paragraph->bidiParagraph->baseLevel;
    paragraphInfo->userInfo = paragraph->userInfo;
}

SB_INTERNAL void TextAnalysisInvalidateParagraphUserInfo(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length)
{
    if (length > 0) {
        SBUInteger lastIndex = index + length - 1;
        SBBoolean isDeferred = analysis->isUserInfoDeferred;
        SBUInteger paragraphIndex;
        SBUInteger lastParagraphIndex;

        paragraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, index);
        lastParagraphIndex = TextAnalysisGetCodeUnitParagraphIndex(analysis, lastIndex);

        for (; paragraphIndex <= lastParagraphIndex; paragraphIndex++) {
            TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

            ReleaseParagraphUserInfo(analysis, paragraph);

            if (!isDeferred) {
                ProvideParagraphUserInfo(analysis, paragraph);
            }
        }
    }
}

SB_INTERNAL void TextAnalysisSetUserInfoDeferred(TextAnalysisRef analysis, SBBoolean isDeferred)
{
    analysis->isUserInfoDeferred = isDeferred;
}

/* =========================================================================
 * Replacement / Flush
 * ========================================================================= */

SB_INTERNAL void TextAnalysisReplaceRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger oldLength,
    SBUInteger newLength)
{
    UpdateParagraphs(analysis, textBuffer, bidiTypesBuffer, index, oldLength, newLength);
}

SB_INTERNAL void TextAnalysisInsertRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger length)
{
    UpdateParagraphs(analysis, textBuffer, bidiTypesBuffer, index, 0, length);
}

SB_INTERNAL void TextAnalysisDeleteRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger length)
{
    UpdateParagraphs(analysis, textBuffer, bidiTypesBuffer, index, length, 0);
}

SB_INTERNAL void TextAnalysisFlush(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer)
{
    SBUInteger paragraphCount = analysis->paragraphs.count;
    SBUInteger paragraphIndex;

    for (paragraphIndex = 0; paragraphIndex < paragraphCount; paragraphIndex++) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

        if (paragraph->needsReanalysis) {
            AnalyzeBidiLevels(analysis, textBuffer, bidiTypesBuffer, paragraph);
            AnalyzeScripts(analysis, textBuffer, paragraph);

            paragraph->needsReanalysis = SBFalse;
        }
    }

    /* Provide user infos only after the whole text is analyzed, as the provider may query it */
    for (paragraphIndex = 0; paragraphIndex < paragraphCount; paragraphIndex++) {
        TextParagraphRef paragraph = ListGetRef(&analysis->paragraphs, paragraphIndex);

        ProvideParagraphUserInfo(analysis, paragraph);
    }
}

#endif
