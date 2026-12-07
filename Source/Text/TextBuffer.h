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
 * Raw code-unit storage for a text object.
 *
 * Holds only the encoding and the code units themselves; has no knowledge of bidirectional
 * properties, script information, or paragraph boundaries.
 */
typedef struct _TextBuffer {
    SBStringEncoding encoding;
    List codeUnits;
} TextBuffer, *TextBufferRef;

/**
 * Initializes an empty text buffer for the given encoding.
 */
SB_INTERNAL void TextBufferInitialize(TextBufferRef buffer, SBStringEncoding encoding);

/**
 * Replaces an already-initialized text buffer's code units with a deep copy of another buffer's
 * code units. The buffer must already be initialized (via `TextBufferInitialize()`) with the same
 * encoding as `source`.
 */
SB_INTERNAL void TextBufferCopyCodeUnits(TextBufferRef buffer, const TextBuffer *source);

/**
 * Finalizes a text buffer and releases its code-unit storage.
 */
SB_INTERNAL void TextBufferFinalize(TextBufferRef buffer);

/**
 * Returns the number of code units currently stored in the buffer.
 */
SB_INTERNAL SBUInteger TextBufferGetLength(TextBufferRef buffer);

/**
 * Returns the maximum number of code units a single code point can occupy in the buffer's
 * encoding.
 */
SB_INTERNAL SBUInteger TextBufferGetMaxCodeUnitsPerCodepoint(TextBufferRef buffer);

/**
 * Returns a raw pointer to the code unit at the given index.
 */
SB_INTERNAL const void *TextBufferGetCodeUnitsPtr(TextBufferRef buffer, SBUInteger index);

/**
 * Populates a codepoint sequence describing the buffer's entire content.
 */
SB_INTERNAL void TextBufferGetCodepointSequence(TextBufferRef buffer, SBCodepointSequence *sequence);

/**
 * Copies a range of code units from the buffer into a caller-provided destination.
 */
SB_INTERNAL void TextBufferGetCodeUnits(TextBufferRef buffer, SBUInteger index, SBUInteger length,
    void *destination);

/**
 * Inserts code units at the specified position, shifting existing content right.
 */
SB_INTERNAL void TextBufferInsertCodeUnits(TextBufferRef buffer, SBUInteger index,
    const void *codeUnitBuffer, SBUInteger codeUnitCount);

/**
 * Removes a contiguous range of code units, shifting trailing content left.
 */
SB_INTERNAL void TextBufferDeleteCodeUnits(TextBufferRef buffer, SBUInteger index, SBUInteger length);

/**
 * Replaces a contiguous range of code units with new content.
 */
SB_INTERNAL void TextBufferReplaceCodeUnits(TextBufferRef buffer, SBUInteger index, SBUInteger oldLength,
    const void *codeUnitBuffer, SBUInteger newLength);

#endif

#endif
