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

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <stddef.h>

#include <API/SBAssert.h>
#include <API/SBAttributeInfo.h>
#include <API/SBAttributeList.h>
#include <API/SBAttributeRegistry.h>

#include "AttributeDictionary.h"

/* Checks whether an item matches a filter; a `NULL` filter matches every item */
static SBBoolean IsItemSelected(SBAttributeListRef attributeList, SBUInteger itemIndex,
    const SBAttributeFilter *filter)
{
    SBBoolean isSelected = SBTrue;

    if (filter) {
        const SBAttributeItem *attributeItem = SBAttributeListGetAt(attributeList, itemIndex);
        SBAttributeID attributeID;

        attributeID = attributeItem->attributeID;

        if (filter->attributeID != SBAttributeIDNone) {
            isSelected = (attributeID == filter->attributeID);
        } else {
            SBAttributeRegistryRef registry = attributeList->registry;
            SBAttributeScope scope = filter->scope;
            SBAttributeGroup group = filter->group;
            const SBAttributeInfo *attributeInfo;

            attributeInfo = SBAttributeRegistryGetInfoReference(registry, attributeID);
            isSelected = (scope == SBAttributeScopeAny || attributeInfo->scope == scope)
                && (group == SBAttributeGroupNone || attributeInfo->group == group);
        }
    }

    return isSelected;
}

/* Returns the index of the first selected item at or after `itemIndex`, or the item count */
static SBUInteger FindSelectedItem(SBAttributeListRef attributeList, SBUInteger itemIndex,
    const SBAttributeFilter *filter)
{
    SBUInteger itemCount = SBAttributeListSize(attributeList);

    while (itemIndex < itemCount && !IsItemSelected(attributeList, itemIndex, filter)) {
        itemIndex += 1;
    }

    return itemIndex;
}

/* Returns the ID of an item, or the largest ID past the end, so that it sorts after every item */
static SBAttributeID GetItemID(SBAttributeListRef attributeList, SBUInteger itemIndex,
    SBUInteger itemCount)
{
    SBAttributeID attributeID = (SBAttributeID)(-1);

    if (itemIndex < itemCount) {
        const SBAttributeItem *attributeItem = SBAttributeListGetAt(attributeList, itemIndex);

        attributeID = attributeItem->attributeID;
    }

    return attributeID;
}

static void AppendItem(SBAttributeListRef attributeList, const SBAttributeItem *attributeItem)
{
    SBUInteger itemCount = SBAttributeListSize(attributeList);
    const void *attributeValue;

    attributeValue = SBAttributeItemGetValuePtr(attributeItem);

    SBAttributeListInsertItem(attributeList, itemCount, attributeItem->attributeID, attributeValue);
}

/* Checks whether two items of the same attribute have equal values */
static SBBoolean IsItemEqual(SBAttributeListRef attributeList, SBUInteger itemIndex,
    SBAttributeListRef otherAttributeList, SBUInteger otherItemIndex)
{
    const SBAttributeItem *attributeItem = SBAttributeListGetAt(attributeList, itemIndex);
    const SBAttributeItem *otherAttributeItem = SBAttributeListGetAt(otherAttributeList,
        otherItemIndex);
    const void *attributeValue;
    const void *otherAttributeValue;

    attributeValue = SBAttributeItemGetValuePtr(attributeItem);
    otherAttributeValue = SBAttributeItemGetValuePtr(otherAttributeItem);

    return SBAttributeRegistryIsEqualAttribute(attributeList->registry, attributeValue,
        otherAttributeValue);
}

/* Checks whether an item has the value that is the default of its attribute */
static SBBoolean IsItemDefault(SBAttributeListRef attributeList, SBUInteger itemIndex,
    SBAttributeListRef defaultList)
{
    SBBoolean isDefault = SBFalse;

    if (defaultList) {
        const SBAttributeItem *attributeItem = SBAttributeListGetAt(attributeList, itemIndex);
        const void *attributeValue;
        const void *defaultValue;

        attributeValue = SBAttributeItemGetValuePtr(attributeItem);
        defaultValue = SBAttributeListGetValue(defaultList, attributeItem->attributeID);

        if (defaultValue) {
            isDefault = SBAttributeRegistryIsEqualAttribute(attributeList->registry, attributeValue,
                defaultValue);
        }
    }

    return isDefault;
}

SB_INTERNAL void AttributeDictionaryInitialize(AttributeDictionaryRef dictionary,
    SBAttributeRegistryRef registry)
{
    dictionary->_list = SBAttributeListCreateWithRegistry(registry);
}

SB_INTERNAL void AttributeDictionaryInitializeWithList(AttributeDictionaryRef dictionary,
    SBAttributeListRef attributeList)
{
    /* The list MUST be bound to a registry. */
    SBAssert(attributeList->registry != NULL);

    dictionary->_list = SBAttributeListRetain(attributeList);
}

SB_INTERNAL void AttributeDictionaryFinalize(AttributeDictionaryRef dictionary)
{
    SBAttributeListRelease(dictionary->_list);
}

SB_INTERNAL void AttributeDictionarySet(AttributeDictionaryRef dictionary,
    const AttributeDictionary *otherDictionary)
{
    AttributeDictionaryFilter(otherDictionary, NULL, dictionary);
}

SB_INTERNAL void AttributeDictionaryPut(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID, const void *attributeValue)
{
    SBAttributeListRef attributeList = dictionary->_list;
    SBBoolean isFound;
    SBUInteger itemIndex;

    itemIndex = SBAttributeListBinarySearchIndex(attributeList, attributeID, &isFound);

    if (isFound) {
        SBAttributeListReplaceItemValue(attributeList, itemIndex, attributeValue);
    } else {
        SBAttributeListInsertItem(attributeList, itemIndex, attributeID, attributeValue);
    }
}

SB_INTERNAL void AttributeDictionaryMerge(AttributeDictionaryRef dictionary,
    const AttributeDictionary *otherDictionary)
{
    SBAttributeListRef otherAttributeList = otherDictionary->_list;
    SBUInteger itemCount;
    SBUInteger itemIndex;

    itemCount = SBAttributeListSize(otherAttributeList);

    for (itemIndex = 0; itemIndex < itemCount; itemIndex++) {
        const SBAttributeItem *attributeItem = SBAttributeListGetAt(otherAttributeList, itemIndex);
        const void *attributeValue;

        attributeValue = SBAttributeItemGetValuePtr(attributeItem);

        AttributeDictionaryPut(dictionary, attributeItem->attributeID, attributeValue);
    }
}

SB_INTERNAL void AttributeDictionaryFilter(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, AttributeDictionaryRef filteredDictionary)
{
    AttributeDictionaryFilterWithDefaults(dictionary, filter, NULL, filteredDictionary);
}

SB_INTERNAL void AttributeDictionaryFilterWithDefaults(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, SBAttributeListRef defaultList,
    AttributeDictionaryRef filteredDictionary)
{
    SBAttributeListRef attributeList = dictionary->_list;
    SBAttributeListRef filteredList = filteredDictionary->_list;
    SBUInteger itemCount;
    SBUInteger defaultCount;
    SBUInteger itemIndex;
    SBUInteger defaultIndex;

    itemCount = SBAttributeListSize(attributeList);
    defaultCount = (defaultList ? SBAttributeListSize(defaultList) : 0);
    itemIndex = FindSelectedItem(attributeList, 0, filter);
    defaultIndex = (defaultList ? FindSelectedItem(defaultList, 0, filter) : 0);

    SBAttributeListClear(filteredList);

    /* Merge the two sorted lists, in which an item of the dictionary hides its default */
    while (itemIndex < itemCount || defaultIndex < defaultCount) {
        const SBAttributeItem *attributeItem;
        SBAttributeID attributeID;
        SBAttributeID defaultAttributeID;

        attributeID = GetItemID(attributeList, itemIndex, itemCount);
        defaultAttributeID = GetItemID(defaultList, defaultIndex, defaultCount);

        if (attributeID <= defaultAttributeID) {
            attributeItem = SBAttributeListGetAt(attributeList, itemIndex);
            itemIndex = FindSelectedItem(attributeList, itemIndex + 1, filter);
        } else {
            attributeItem = SBAttributeListGetAt(defaultList, defaultIndex);
        }
        if (defaultAttributeID <= attributeID) {
            defaultIndex = FindSelectedItem(defaultList, defaultIndex + 1, filter);
        }

        AppendItem(filteredList, attributeItem);
    }
}

SB_INTERNAL const void *AttributeDictionaryFindValue(const AttributeDictionary *dictionary,
    SBAttributeID attributeID)
{
    return SBAttributeListGetValue(dictionary->_list, attributeID);
}

SB_INTERNAL SBBoolean AttributeDictionaryMatchAll(const AttributeDictionary *dictionary,
    const SBAttributeFilter *filter, const AttributeDictionary *otherDictionary,
    SBAttributeListRef defaultList)
{
    SBAttributeListRef attributeList = dictionary->_list;
    SBAttributeListRef otherAttributeList = otherDictionary->_list;
    SBBoolean isMatching = SBTrue;
    SBUInteger itemCount;
    SBUInteger otherItemCount;
    SBUInteger itemIndex;
    SBUInteger otherItemIndex;

    itemCount = SBAttributeListSize(attributeList);
    otherItemCount = SBAttributeListSize(otherAttributeList);

    itemIndex = FindSelectedItem(attributeList, 0, filter);
    otherItemIndex = FindSelectedItem(otherAttributeList, 0, filter);

    /*
     * Walk the two sorted lists together. An attribute of only one of them is compared with its
     * default, and one of neither has the default in both.
     */
    while (isMatching && (itemIndex < itemCount || otherItemIndex < otherItemCount)) {
        SBAttributeID attributeID;
        SBAttributeID otherAttributeID;

        attributeID = GetItemID(attributeList, itemIndex, itemCount);
        otherAttributeID = GetItemID(otherAttributeList, otherItemIndex, otherItemCount);

        if (attributeID == otherAttributeID) {
            isMatching = IsItemEqual(attributeList, itemIndex, otherAttributeList, otherItemIndex);
        } else if (attributeID < otherAttributeID) {
            isMatching = IsItemDefault(attributeList, itemIndex, defaultList);
        } else {
            isMatching = IsItemDefault(otherAttributeList, otherItemIndex, defaultList);
        }

        if (attributeID <= otherAttributeID) {
            itemIndex = FindSelectedItem(attributeList, itemIndex + 1, filter);
        }
        if (otherAttributeID <= attributeID) {
            otherItemIndex = FindSelectedItem(otherAttributeList, otherItemIndex + 1, filter);
        }
    }

    return isMatching;
}

SB_INTERNAL void AttributeDictionaryRemove(AttributeDictionaryRef dictionary,
    SBAttributeID attributeID)
{
    SBAttributeListRef attributeList = dictionary->_list;
    SBBoolean isFound;
    SBUInteger itemIndex;

    itemIndex = SBAttributeListBinarySearchIndex(attributeList, attributeID, &isFound);

    if (isFound) {
        SBAttributeListRemoveItem(attributeList, itemIndex);
    }
}

SB_INTERNAL void AttributeDictionaryClear(AttributeDictionaryRef dictionary)
{
    SBAttributeListClear(dictionary->_list);
}

#endif
