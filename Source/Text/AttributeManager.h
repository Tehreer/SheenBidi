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

#ifndef _SB_INTERNAL_ATTRIBUTE_MANAGER_H
#define _SB_INTERNAL_ATTRIBUTE_MANAGER_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeList.h>
#include <SheenBidi/SBAttributeRegistry.h>

#include <Core/List.h>
#include <Text/AttributeDictionary.h>
#include <Text/TextAnalysis.h>

/**
 * The attributes of the code units from `index` up to the start of the next entry.
 */
typedef struct _AttributeEntry {
    SBUInteger index;
    AttributeDictionary attributes;
} AttributeEntry;

/**
 * The attributes of a text, as sorted entries covering all of its code units. Paragraph-scoped
 * attributes are kept the same over each paragraph of `analysis`.
 */
typedef struct _AttributeManager {
    TextAnalysisRef analysis;
    SBAttributeRegistryRef _registry;
    SBAttributeListRef defaultAttributes;   /**< Never edited; `NULL` without defaults. */
    SBUInteger _stringLength;
    LIST(AttributeEntry) _entries;
} AttributeManager, *AttributeManagerRef;

/**
 * Initializes a manager for an empty text. Without a registry, every operation does nothing.
 * `defaultList` holds the values that attributes have where they are not set. It MUST belong to
 * the registry, is retained, and can be `NULL`.
 */
SB_INTERNAL void AttributeManagerInitialize(AttributeManagerRef manager, TextAnalysisRef analysis,
    SBAttributeRegistryRef registry, SBAttributeListRef defaultList);

/**
 * Finalizes a manager, releasing all attribute values.
 */
SB_INTERNAL void AttributeManagerFinalize(AttributeManagerRef manager);

/**
 * Replaces the attributes of a manager with those of another one of the same registry.
 */
SB_INTERNAL void AttributeManagerCopyAttributes(AttributeManagerRef manager,
    const AttributeManager *sourceManager);

/**
 * Checks whether two managers have equal defaults, and every code unit has equal attributes set in
 * them. They MUST have the same registry and, if they have one, the same length.
 */
SB_INTERNAL SBBoolean AttributeManagerIsEqual(const AttributeManager *manager,
    const AttributeManager *otherManager);

/**
 * Returns the entry holding a code unit, optionally reporting its list index and its end.
 */
SB_INTERNAL AttributeEntry *AttributeManagerFindEntry(AttributeManagerRef manager,
    SBUInteger stringIndex, SBUInteger *entryIndex, SBUInteger *entryEnd);

/**
 * Updates the attributes after a range of code units was replaced; the analysis MUST already be
 * updated. The new code units take the attributes of the first replaced code unit.
 */
SB_INTERNAL void AttributeManagerReplaceRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger oldLength, SBUInteger newLength);

/**
 * Updates the attributes after code units were inserted; the analysis MUST already be updated. The
 * new code units take the attributes of the previous code unit, or of the next one at the start of
 * a paragraph.
 */
SB_INTERNAL void AttributeManagerInsertRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length);

/**
 * Updates the attributes after a range of code units was deleted; the analysis MUST already be
 * updated.
 */
SB_INTERNAL void AttributeManagerDeleteRange(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length);

/**
 * Sets an attribute over a range, widened to whole paragraphs for a paragraph-scoped attribute.
 */
SB_INTERNAL void AttributeManagerSetAttribute(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length, SBAttributeID attributeID, const void *attributeValue);

/**
 * Removes an attribute from a range, narrowed to whole paragraphs for a paragraph-scoped
 * attribute.
 */
SB_INTERNAL void AttributeManagerRemoveAttribute(AttributeManagerRef manager, SBUInteger index,
    SBUInteger length, SBAttributeID attributeID);

/**
 * Moves `runStart` to the end of the run over which the attributes matching a filter stay the same,
 * stopping at `rangeEnd`, and puts them in `output`. An attribute that is not set has its default
 * value. Returns `SBFalse` if no run is left.
 */
SB_INTERNAL SBBoolean AttributeManagerGetOnwardRun(AttributeManagerRef manager,
    SBUInteger *runStart, SBUInteger rangeEnd, const SBAttributeFilter *filter,
    AttributeDictionaryRef runAttributes);

#endif

#endif
