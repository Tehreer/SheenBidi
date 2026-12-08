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

#ifndef _SB_INTERNAL_BIDI_TYPES_BUFFER_H
#define _SB_INTERNAL_BIDI_TYPES_BUFFER_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <Core/List.h>
#include <Text/TextBuffer.h>

/**
 * The bidirectional type of every code unit of a `TextBuffer`, kept up to date on every edit.
 */
typedef struct _BidiTypesBuffer {
    LIST(SBBidiType) bidiTypes;
} BidiTypesBuffer, *BidiTypesBufferRef;

/**
 * Initializes an empty buffer.
 */
SB_INTERNAL void BidiTypesBufferInitialize(BidiTypesBufferRef bidiTypesBuffer);

/**
 * Replaces the bidi types of a buffer with those of another buffer.
 */
SB_INTERNAL void BidiTypesBufferCopyBidiTypes(BidiTypesBufferRef bidiTypesBuffer,
    const BidiTypesBuffer *sourceBuffer);

/**
 * Finalizes a buffer and releases its storage.
 */
SB_INTERNAL void BidiTypesBufferFinalize(BidiTypesBufferRef bidiTypesBuffer);

/**
 * Returns a pointer to the bidi type at an index.
 */
SB_INTERNAL const SBBidiType *BidiTypesBufferGetPtr(BidiTypesBufferRef bidiTypesBuffer,
    SBUInteger index);

/**
 * Copies the bidi types of a range into a caller-provided buffer.
 */
SB_INTERNAL void BidiTypesBufferGetBidiTypes(BidiTypesBufferRef bidiTypesBuffer, SBUInteger index,
    SBUInteger length, SBBidiType *outputBidiTypes);

/**
 * Updates the bidi types after a range of code units was replaced in `buffer`.
 */
SB_INTERNAL void BidiTypesBufferReplaceRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger oldLength, SBUInteger newLength);

/**
 * Updates the bidi types after code units were inserted into `buffer`.
 */
SB_INTERNAL void BidiTypesBufferInsertRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger length);

/**
 * Updates the bidi types after a range of code units was deleted from `buffer`.
 */
SB_INTERNAL void BidiTypesBufferDeleteRange(BidiTypesBufferRef bidiTypesBuffer,
    TextBufferRef textBuffer, SBUInteger index, SBUInteger length);

#endif

#endif
