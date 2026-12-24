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

#include <Core/List.h>

#include "TextBuffer.h"

static SBUInteger GetCodeUnitSize(SBStringEncoding encoding)
{
    SBUInteger codeUnitSize = 0;

    switch (encoding) {
    case SBStringEncodingUTF8:
        codeUnitSize = sizeof(SBUInt8);
        break;

    case SBStringEncodingUTF16:
        codeUnitSize = sizeof(SBUInt16);
        break;

    case SBStringEncodingUTF32:
        codeUnitSize = sizeof(SBUInt32);
        break;

    default:
        break;
    }

    return codeUnitSize;
}

static void CopyCodeUnits(TextBufferRef textBuffer, SBUInteger index, const void *codeUnits,
    SBUInteger length)
{
    SBUInteger byteCount = length * textBuffer->codeUnits.itemSize;
    void *targetCodeUnits;

    targetCodeUnits = ListGetPtr(&textBuffer->codeUnits, index);
    memcpy(targetCodeUnits, codeUnits, byteCount);
}

SB_INTERNAL void TextBufferInitialize(TextBufferRef textBuffer, SBStringEncoding encoding)
{
    SBUInteger codeUnitSize = GetCodeUnitSize(encoding);

    textBuffer->encoding = encoding;
    ListInitialize(&textBuffer->codeUnits, codeUnitSize);
}

SB_INTERNAL void TextBufferCopyCodeUnits(TextBufferRef textBuffer, const TextBuffer *sourceBuffer)
{
    SBUInteger oldLength = textBuffer->codeUnits.count;
    const void *codeUnits = sourceBuffer->codeUnits.data;
    SBUInteger newLength = sourceBuffer->codeUnits.count;

    TextBufferReplaceCodeUnits(textBuffer, 0, oldLength, codeUnits, newLength);
}

SB_INTERNAL void TextBufferFinalize(TextBufferRef textBuffer)
{
    ListFinalize(&textBuffer->codeUnits);
}

SB_INTERNAL SBUInteger TextBufferGetLength(TextBufferRef textBuffer)
{
    return textBuffer->codeUnits.count;
}

SB_INTERNAL SBBoolean TextBufferIsEqual(const TextBuffer *textBuffer, const TextBuffer *otherBuffer)
{
    SBUInteger codeUnitCount = textBuffer->codeUnits.count;
    SBBoolean isEqual;

    isEqual = (textBuffer->encoding == otherBuffer->encoding
        && codeUnitCount == otherBuffer->codeUnits.count);

    /* Empty buffers may have no storage, which must not be passed to `memcmp` */
    if (isEqual && codeUnitCount > 0) {
        SBUInteger byteCount = codeUnitCount * textBuffer->codeUnits.itemSize;
        int comparisonResult;

        comparisonResult = memcmp(textBuffer->codeUnits.data, otherBuffer->codeUnits.data,
            byteCount);
        isEqual = (comparisonResult == 0);
    }

    return isEqual;
}

SB_INTERNAL SBUInteger TextBufferGetMaxCodeUnitsPerCodepoint(TextBufferRef textBuffer)
{
    SBUInteger codeUnitCount = 0;

    switch (textBuffer->encoding) {
    case SBStringEncodingUTF8:
        codeUnitCount = 4;
        break;

    case SBStringEncodingUTF16:
        codeUnitCount = 2;
        break;

    case SBStringEncodingUTF32:
        codeUnitCount = 1;
        break;

    default:
        break;
    }

    return codeUnitCount;
}

SB_INTERNAL const void *TextBufferGetCodeUnitsPtr(TextBufferRef textBuffer, SBUInteger index)
{
    return ListGetPtr(&textBuffer->codeUnits, index);
}

SB_INTERNAL void TextBufferGetCodepointSequence(TextBufferRef textBuffer,
    SBCodepointSequence *codepointSequence)
{
    codepointSequence->stringEncoding = textBuffer->encoding;
    codepointSequence->stringBuffer = textBuffer->codeUnits.data;
    codepointSequence->stringLength = textBuffer->codeUnits.count;
}

SB_INTERNAL void TextBufferGetCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger length, void *outputCodeUnits)
{
    SBUInteger byteCount = length * textBuffer->codeUnits.itemSize;
    const void *sourceCodeUnits;

    if (length > 0) {
        sourceCodeUnits = ListGetPtr(&textBuffer->codeUnits, index);
        memcpy(outputCodeUnits, sourceCodeUnits, byteCount);
    }
}

SB_INTERNAL void TextBufferInsertCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    const void *codeUnits, SBUInteger length)
{
    if (length > 0) {
        ListReserveRange(&textBuffer->codeUnits, index, length);
        CopyCodeUnits(textBuffer, index, codeUnits, length);
    }
}

SB_INTERNAL void TextBufferDeleteCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger length)
{
    ListRemoveRange(&textBuffer->codeUnits, index, length);
}

SB_INTERNAL void TextBufferReplaceCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger oldLength, const void *codeUnits, SBUInteger newLength)
{
    if (newLength > oldLength) {
        ListReserveRange(&textBuffer->codeUnits, index, newLength - oldLength);
    } else {
        ListRemoveRange(&textBuffer->codeUnits, index, oldLength - newLength);
    }

    if (newLength > 0) {
        CopyCodeUnits(textBuffer, index, codeUnits, newLength);
    }
}

#endif
