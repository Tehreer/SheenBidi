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

#ifndef _SB_INTERNAL_ATTRIBUTE_DICTIONARY_H
#define _SB_INTERNAL_ATTRIBUTE_DICTIONARY_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBAttributeRegistry.h>
#include <API/SBAttributeList.h>

/**
 * Filter-only sentinel scope value that matches attributes of any scope. Never a real attribute's
 * registered scope, and deliberately not part of the public `SBAttributeScope` enum, so callers
 * can only reach "any scope" filtering through `SBAttributeFilterMakeAny`.
 */
#define AttributeScopeAny  ((SBAttributeScope)0xFF)

typedef struct _AttributeDictionary {
    SBAttributeListRef _list;
} AttributeDictionary, *AttributeDictionaryRef;

/**
 * Initializes an attribute dictionary, allocating a fresh, independently-retained
 * `SBAttributeListRef` (via `SBAttributeListCreate`) to back its storage.
 */
SB_INTERNAL void AttributeDictionaryInitialize(AttributeDictionaryRef dictionary,
    SBAttributeRegistryRef registry);

/**
 * Finalizes an attribute dictionary, releasing its own reference to the underlying attribute
 * list. If no other reference was taken (e.g. via `AttributeDictionaryRelinquish`), the list's
 * values are released and its storage is freed.
 */
SB_INTERNAL void AttributeDictionaryFinalize(AttributeDictionaryRef dictionary);

/**
 * Creates a new attribute dictionary on the heap.
 */
SB_INTERNAL AttributeDictionaryRef AttributeDictionaryCreate(SBAttributeRegistryRef registry);

/**
 * Finalizes and deallocates an attribute dictionary previously obtained from
 * `AttributeDictionaryCreate`.
 */
SB_INTERNAL void AttributeDictionaryDestroy(AttributeDictionaryRef dictionary);

#define AttributeDictionaryGetCount(dictionary)     \
    SBAttributeListSize((dictionary)->_list)

/**
 * Checks whether an attribute dictionary is empty.
 */
SB_INTERNAL SBBoolean AttributeDictionaryIsEmpty(AttributeDictionaryRef dictionary);

/**
 * Clears this dictionary and copies all attributes from the source, retaining their values
 * through the source's registry (`other`'s underlying list's stored registry).
 */
SB_INTERNAL void AttributeDictionarySet(AttributeDictionaryRef dictionary,
    AttributeDictionaryRef other);

/**
 * Adds or updates an attribute item in the dictionary, retaining the value through the
 * dictionary's own registry (its underlying list's stored registry).
 *
 * If the attribute exists, updates its value; otherwise inserts it in sorted order.
 */
SB_INTERNAL void AttributeDictionaryPut(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID, const void *attributeValue, SBBoolean *unchanged);

/**
 * Merges all attributes from another dictionary into this dictionary, retaining values through
 * the destination dictionary's own registry.
 */
SB_INTERNAL void AttributeDictionaryMerge(AttributeDictionaryRef dictionary,
    AttributeDictionaryRef other, SBBoolean *unchanged);

/**
 * Retrieves filtered attributes matching the specified scope and group. Each matching value is
 * retained anew into `result` through its underlying list's registry, so `result` becomes an
 * independent owner of its filtered contents and must be cleared, finalized, or destroyed
 * normally once no longer needed -- it does not borrow from `dictionary`.
 */
SB_INTERNAL void AttributeDictionaryFilter(AttributeDictionaryRef dictionary,
    SBAttributeScope targetScope, SBAttributeGroup targetGroup, AttributeDictionaryRef result);

/**
 * Searches for an attribute value by ID.
 */
SB_INTERNAL const void *AttributeDictionaryFindValue(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID);

/**
 * Checks if any attribute matching the specified scope and group exists in the dictionary.
 */
SB_INTERNAL SBBoolean AttributeDictionaryMatchAny(AttributeDictionaryRef dictionary,
    SBAttributeScope targetScope, SBAttributeGroup targetGroup);

/**
 * Checks if all filtered attributes have equal values between two dictionaries.
 *
 * Compares filtered attributes (by scope and group) for equality and verifies both dictionaries
 * have the same filtered content. Uses `dictionary`'s own registry for equality comparison.
 */
SB_INTERNAL SBBoolean AttributeDictionaryMatchAll(AttributeDictionaryRef dictionary,
    SBAttributeScope targetScope, SBAttributeGroup targetGroup, AttributeDictionaryRef other);

/**
 * Removes an attribute with the specified ID, releasing its value through the dictionary's own
 * registry.
 */
SB_INTERNAL void AttributeDictionaryRemove(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID, SBBoolean *unchanged);

/**
 * Removes all attributes from the dictionary, releasing their values through the dictionary's own
 * registry.
 */
SB_INTERNAL void AttributeDictionaryClear(AttributeDictionaryRef dictionary);

/**
 * Returns a new, independently-retained reference to the dictionary's underlying attribute list.
 *
 * Since the dictionary's storage is itself an `SBAttributeListRef` object (allocated by
 * `AttributeDictionaryInitialize`/`Create`), this is simply an extra retain on that object, not a
 * copy or a transfer of ownership — `dictionary` is left fully valid and should still be finalized
 * or destroyed normally once it is no longer needed.
 */
SB_INTERNAL SBAttributeListRef AttributeDictionaryRelinquish(AttributeDictionaryRef dictionary);

#endif

#endif
