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

#ifndef _SB_INTERNAL_TEXT_ANALYSIS_H
#define _SB_INTERNAL_TEXT_ANALYSIS_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBParagraph.h>
#include <SheenBidi/SBScript.h>
#include <SheenBidi/SBScriptLocator.h>
#include <SheenBidi/SBTextConfig.h>
#include <SheenBidi/SBText.h>
#include <SheenBidi/SBTextType.h>

#include <Core/List.h>
#include <Text/BidiTypesBuffer.h>
#include <Text/TextBuffer.h>

typedef struct _TextParagraph {
    SBUInteger index;
    SBUInteger length;
    SBBoolean needsReanalysis;
    SBParagraphRef bidiParagraph;
    const void *userInfo;
    LIST(SBScript) scripts;
} TextParagraph, *TextParagraphRef;

/**
 * Paragraphs of a text with their bidi levels, scripts and user infos. Edits only mark paragraphs
 * for reanalysis, which `TextAnalysisFlush()` performs.
 */
typedef struct _TextAnalysis {
    SBTextRef ownerText;
    SBLevel baseLevel;
    SBScriptLocatorRef scriptLocator;
    LIST(TextParagraph) paragraphs;
    SBParagraphUserInfoProtocol userInfoProtocol;
    void *userInfoContext;
    SBBoolean isUserInfoDeferred;
} TextAnalysis, *TextAnalysisRef;

/**
 * Initializes an analysis without any paragraphs.
 */
SB_INTERNAL void TextAnalysisInitialize(TextAnalysisRef analysis, SBTextRef ownerText,
    SBLevel baseLevel, const SBParagraphUserInfoProtocol *userInfoProtocol, void *userInfoContext);

/**
 * Replaces the paragraphs with those of a source sharing the same user info protocol.
 */
SB_INTERNAL void TextAnalysisCopyParagraphs(TextAnalysisRef analysis,
    const TextAnalysis *sourceAnalysis);

/**
 * Releases all paragraphs and the script locator.
 */
SB_INTERNAL void TextAnalysisFinalize(TextAnalysisRef analysis);

/**
 * Returns the list index of the paragraph containing a code unit, or `SBInvalidIndex`.
 */
SB_INTERNAL SBUInteger TextAnalysisGetCodeUnitParagraphIndex(TextAnalysisRef analysis,
    SBUInteger codeUnitIndex);

/**
 * Copies the scripts of a range of code units.
 */
SB_INTERNAL void TextAnalysisGetScripts(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length, SBScript *outputScripts);

/**
 * Copies the resolved levels of a range of code units.
 */
SB_INTERNAL void TextAnalysisGetResolvedLevels(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length, SBLevel *outputLevels);

/**
 * Gets the info of the paragraph containing a code unit.
 */
SB_INTERNAL void TextAnalysisGetCodeUnitParagraphInfo(TextAnalysisRef analysis, SBUInteger index,
    SBParagraphInfo *paragraphInfo);

/**
 * Releases the user infos of the paragraphs in a range and, unless deferred, provides new ones.
 */
SB_INTERNAL void TextAnalysisInvalidateParagraphUserInfo(TextAnalysisRef analysis, SBUInteger index,
    SBUInteger length);

/**
 * Sets whether invalidated user infos are provided again only by `TextAnalysisFlush()`.
 */
SB_INTERNAL void TextAnalysisSetUserInfoDeferred(TextAnalysisRef analysis, SBBoolean isDeferred);

/**
 * Re-segments the paragraphs around a range of code units replaced in the buffer.
 */
SB_INTERNAL void TextAnalysisReplaceRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger oldLength,
    SBUInteger newLength);

/**
 * Re-segments the paragraphs around code units inserted into the buffer.
 */
SB_INTERNAL void TextAnalysisInsertRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger length);

/**
 * Re-segments the paragraphs around a range of code units deleted from the buffer.
 */
SB_INTERNAL void TextAnalysisDeleteRange(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer, SBUInteger index, SBUInteger length);

/**
 * Analyzes the paragraphs marked for reanalysis and provides the missing user infos.
 */
SB_INTERNAL void TextAnalysisFlush(TextAnalysisRef analysis, TextBufferRef textBuffer,
    BidiTypesBufferRef bidiTypesBuffer);

#endif

#endif
