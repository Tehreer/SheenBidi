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

#ifndef _SB_INTERNAL_TEXT_BUFFER_H
#define _SB_INTERNAL_TEXT_BUFFER_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBCodepointSequence.h>

#include <Core/List.h>

/**
 * The code units of a text in their encoding.
 */
typedef struct _TextBuffer {
    SBStringEncoding encoding;
    List codeUnits;
} TextBuffer, *TextBufferRef;

/**
 * Initializes an empty buffer for the given encoding.
 */
SB_INTERNAL void TextBufferInitialize(TextBufferRef textBuffer, SBStringEncoding encoding);

/**
 * Replaces the code units of a buffer with those of another buffer of the same encoding.
 */
SB_INTERNAL void TextBufferCopyCodeUnits(TextBufferRef textBuffer, const TextBuffer *sourceBuffer);

/**
 * Finalizes a buffer and releases its storage.
 */
SB_INTERNAL void TextBufferFinalize(TextBufferRef textBuffer);

/**
 * Returns the number of code units in a buffer.
 */
SB_INTERNAL SBUInteger TextBufferGetLength(TextBufferRef textBuffer);

/**
 * Checks whether two buffers have the same encoding and the same code units.
 */
SB_INTERNAL SBBoolean TextBufferIsEqual(const TextBuffer *textBuffer,
    const TextBuffer *otherBuffer);

/**
 * Returns the most code units a code point can take in the encoding of a buffer.
 */
SB_INTERNAL SBUInteger TextBufferGetMaxCodeUnitsPerCodepoint(TextBufferRef textBuffer);

/**
 * Returns a pointer to the code unit at an index.
 */
SB_INTERNAL const void *TextBufferGetCodeUnitsPtr(TextBufferRef textBuffer, SBUInteger index);

/**
 * Describes the whole content of a buffer as a codepoint sequence.
 */
SB_INTERNAL void TextBufferGetCodepointSequence(TextBufferRef textBuffer,
    SBCodepointSequence *codepointSequence);

/**
 * Copies a range of code units into a caller-provided destination.
 */
SB_INTERNAL void TextBufferGetCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger length, void *outputCodeUnits);

/**
 * Inserts code units at an index.
 */
SB_INTERNAL void TextBufferInsertCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    const void *codeUnits, SBUInteger length);

/**
 * Deletes a range of code units.
 */
SB_INTERNAL void TextBufferDeleteCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger length);

/**
 * Replaces a range of code units with new ones.
 */
SB_INTERNAL void TextBufferReplaceCodeUnits(TextBufferRef textBuffer, SBUInteger index,
    SBUInteger oldLength, const void *codeUnits, SBUInteger newLength);

#endif

#endif
