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

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeRegistry.h>

#include <API/SBAttributeList.h>

/**
 * A set of attributes sorted by ID, holding a reference to each value through its registry.
 */
typedef struct _AttributeDictionary {
    SBAttributeListRef _list;
} AttributeDictionary, *AttributeDictionaryRef;

/**
 * Initializes an empty dictionary backed by a new attribute list bound to `registry`.
 */
SB_INTERNAL void AttributeDictionaryInitialize(AttributeDictionaryRef dictionary,
    SBAttributeRegistryRef registry);

/**
 * Initializes a dictionary backed by an existing list, which MUST be bound to a registry.
 */
SB_INTERNAL void AttributeDictionaryInitializeWithList(AttributeDictionaryRef dictionary,
    SBAttributeListRef attributeList);

/**
 * Finalizes a dictionary, releasing its reference to the backing list.
 */
SB_INTERNAL void AttributeDictionaryFinalize(AttributeDictionaryRef dictionary);

/**
 * Returns the number of attributes in a dictionary.
 */
#define AttributeDictionaryGetCount(dictionary)     \
    SBAttributeListSize((dictionary)->_list)

/**
 * Replaces the attributes of a dictionary with those of another one of the same registry.
 */
SB_INTERNAL void AttributeDictionarySet(AttributeDictionaryRef dictionary,
    const AttributeDictionary *otherDictionary);

/**
 * Adds an attribute, or replaces its value if the dictionary already has it.
 */
SB_INTERNAL void AttributeDictionaryPut(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID, const void *attributeValue);

/**
 * Puts every attribute of another dictionary into a dictionary.
 */
SB_INTERNAL void AttributeDictionaryMerge(AttributeDictionaryRef dictionary,
    const AttributeDictionary *otherDictionary);

/**
 * Replaces the attributes of `result` with those of a dictionary matching a filter, which selects
 * all of them if it is `NULL`.
 */
SB_INTERNAL void AttributeDictionaryFilter(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, AttributeDictionaryRef filteredDictionary);

/**
 * Replaces the attributes of `filteredDictionary` with the matching ones of a dictionary, and the
 * matching defaults of the attributes that the dictionary does not have. The defaults MUST belong
 * to the registry of the dictionary, and can be `NULL`.
 */
SB_INTERNAL void AttributeDictionaryFilterWithDefaults(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, SBAttributeListRef defaultList,
    AttributeDictionaryRef filteredDictionary);

/**
 * Returns the value of an attribute, or `NULL` if the dictionary does not have it.
 */
SB_INTERNAL const void *AttributeDictionaryFindValue(const AttributeDictionary *dictionary,
    SBAttributeID attributeID);

/**
 * Checks whether two dictionaries have equal attributes matching a filter, which selects all of
 * them if it is `NULL`. An attribute that only one of them has matches if its value equals the one
 * in `defaultList`, which can be `NULL`.
 */
SB_INTERNAL SBBoolean AttributeDictionaryMatchAll(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, const AttributeDictionary *otherDictionary,
    SBAttributeListRef defaultList);

/**
 * Removes an attribute if the dictionary has it.
 */
SB_INTERNAL void AttributeDictionaryRemove(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID);

/**
 * Removes all attributes of a dictionary.
 */
SB_INTERNAL void AttributeDictionaryClear(AttributeDictionaryRef dictionary);

#endif

#endif
