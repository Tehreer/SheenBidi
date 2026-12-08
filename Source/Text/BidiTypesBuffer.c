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

#include <API/SBCodepoint.h>
#include <API/SBCodepointSequence.h>
#include <Core/List.h>
#include <Text/TextBuffer.h>

#include "BidiTypesBuffer.h"

/**
 * Determines the bidi types of the code units in a range, along with the code points around it,
 * as an edit can change how they decode.
 */
static void DetermineChunkBidiTypes(BidiTypesBufferRef bidiTypesBuffer, TextBufferRef textBuffer,
    SBUInteger index, SBUInteger length)
{
    SBUInteger codeUnitCount = TextBufferGetLength(textBuffer);

    if (codeUnitCount > 0) {
        const void *codeUnits = textBuffer->codeUnits.data;
        SBStringEncoding encoding = textBuffer->encoding;
        SBUInteger marginLength;
        SBUInteger startIndex;
        SBUInteger endIndex;
        SBUInteger targetLength;

        marginLength = TextBufferGetMaxCodeUnitsPerCodepoint(textBuffer);

        startIndex = (index > marginLength ? index - marginLength : 0);
        endIndex = (index + length) + marginLength;
        endIndex = (endIndex < codeUnitCount ? endIndex : codeUnitCount) - 1;

        SBCodepointSkipToStart(codeUnits, codeUnitCount, encoding, &startIndex);
        SBCodepointSkipToEnd(codeUnits, codeUnitCount, encoding, &endIndex);

        targetLength = endIndex - startIndex;

        if (targetLength > 0) {
            const void *stringBuffer;
            SBBidiType *bidiTypes;
            SBCodepointSequence codepointSequence;

            stringBuffer = SBCodepointGetBufferOffset(codeUnits, encoding, startIndex);
            bidiTypes = &bidiTypesBuffer->bidiTypes.items[startIndex];

            codepointSequence.stringEncoding = encoding;
            codepointSequence.stringBuffer = stringBuffer;
            codepointSequence.stringLength = targetLength;

            SBCodepointSequenceDetermineBidiTypes(&codepointSequence, bidiTypes);
        }
    }
}

SB_INTERNAL void BidiTypesBufferInitialize(BidiTypesBufferRef bidiTypesBuffer)
{
    ListInitialize(&bidiTypesBuffer->bidiTypes, sizeof(SBBidiType));
}

SB_INTERNAL void BidiTypesBufferCopyBidiTypes(BidiTypesBufferRef bidiTypesBuffer,
    const BidiTypesBuffer *sourceBuffer)
{
    SBUInteger bidiTypeCount = sourceBuffer->bidiTypes.count;
    SBUInteger byteCount = bidiTypeCount * sizeof(SBBidiType);

    ListRemoveAll(&bidiTypesBuffer->bidiTypes);

    if (bidiTypeCount > 0) {
        ListReserveRange(&bidiTypesBuffer->bidiTypes, 0, bidiTypeCount);
        memcpy(bidiTypesBuffer->bidiTypes.items, sourceBuffer->bidiTypes.items, byteCount);
    }
}

SB_INTERNAL void BidiTypesBufferFinalize(BidiTypesBufferRef bidiTypesBuffer)
{
    ListFinalize(&bidiTypesBuffer->bidiTypes);
}

SB_INTERNAL const SBBidiType *BidiTypesBufferGetPtr(BidiTypesBufferRef bidiTypesBuffer,
    SBUInteger index)
{
    return &bidiTypesBuffer->bidiTypes.items[index];
}

SB_INTERNAL void BidiTypesBufferGetBidiTypes(BidiTypesBufferRef bidiTypesBuffer, SBUInteger index,
    SBUInteger length, SBBidiType *outputBidiTypes)
{
    const SBBidiType *inputBidiTypes = &bidiTypesBuffer->bidiTypes.items[index];
    SBUInteger byteCount = length * sizeof(SBBidiType);

    memcpy(outputBidiTypes, inputBidiTypes, byteCount);
}

SB_INTERNAL void BidiTypesBufferReplaceRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger oldLength, SBUInteger newLength)
{
    if (newLength > oldLength) {
        ListReserveRange(&bidiTypesBuffer->bidiTypes, index, newLength - oldLength);
    } else {
        ListRemoveRange(&bidiTypesBuffer->bidiTypes, index, oldLength - newLength);
    }

    DetermineChunkBidiTypes(bidiTypesBuffer, textBuffer, index, newLength);
}

SB_INTERNAL void BidiTypesBufferInsertRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger length)
{
    ListReserveRange(&bidiTypesBuffer->bidiTypes, index, length);
    DetermineChunkBidiTypes(bidiTypesBuffer, textBuffer, index, length);
}

SB_INTERNAL void BidiTypesBufferDeleteRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger length)
{
    ListRemoveRange(&bidiTypesBuffer->bidiTypes, index, length);
    DetermineChunkBidiTypes(bidiTypesBuffer, textBuffer, index, 0);
}

#endif
