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

#include <API/SBAssert.h>
#include <API/SBAttributeInfo.h>
#include <API/SBAttributeRegistry.h>
#include <Core/List.h>
#include <Core/Object.h>

#include "SBAttributeList.h"

/**
 * Returns the size of an item holding an attribute ID followed by a value of `valueSize` bytes.
 */
static SBUInteger GetItemSize(SBUInteger valueSize)
{
    SBUInteger idSize = sizeof(SBAttributeID);

    return idSize + SBUIntegerAlignSize(valueSize, idSize);
}

/**
 * Releases the value of the item at `itemIndex` through the list's registry.
 */
static void ReleaseItemValue(SBAttributeListRef list, SBUInteger itemIndex)
{
    SBAttributeItem *attributeItem = ListGetPtr(&list->_list, itemIndex);
    const void *attributeValue;

    attributeValue = SBAttributeItemGetValuePtr(attributeItem);

    SBAttributeRegistryReleaseAttribute(list->registry, attributeValue);
}

/**
 * Releases the value of every item through the list's registry, if the list is bound, and removes
 * all items while keeping the storage.
 */
static void ReleaseAllItems(SBAttributeListRef list)
{
    if (list->registry) {
        SBUInteger itemCount = list->_list.count;
        SBUInteger itemIndex;

        for (itemIndex = 0; itemIndex < itemCount; itemIndex++) {
            ReleaseItemValue(list, itemIndex);
        }
    }

    ListRemoveAll(&list->_list);
}

/**
 * Cleans up resources associated with a retained attribute list, releasing every item's value
 * through the list's own registry and freeing its underlying storage.
 */
static void FinalizeAttributeList(ObjectRef object)
{
    SBAttributeListRef list = object;

    ReleaseAllItems(list);

    if (list->registry) {
        SBAttributeRegistryRelease(list->registry);
    }

    ListFinalize(&list->_list);
}

SB_INTERNAL SBAttributeListRef SBAttributeListCreateWithRegistry(SBAttributeRegistryRef registry)
{
    SBAttributeListRef list = SBAttributeListCreate();

    if (list) {
        SBAttributeListBindRegistry(list, registry);
    }

    return list;
}

SB_INTERNAL void SBAttributeListBindRegistry(SBAttributeListRef list,
    SBAttributeRegistryRef registry)
{
    /* The registry MUST be valid. */
    SBAssert(registry != NULL);

    if (list->registry != registry) {
        SBUInteger itemSize = GetItemSize(registry->valueSize);

        ReleaseAllItems(list);

        if (list->registry) {
            SBAttributeRegistryRelease(list->registry);
        }
        list->registry = SBAttributeRegistryRetain(registry);

        if (list->_list.itemSize != itemSize) {
            ListFinalize(&list->_list);
            ListInitialize(&list->_list, itemSize);
        }
    }
}

SB_INTERNAL SBBoolean SBAttributeListReserve(SBAttributeListRef list, SBUInteger itemCount)
{
    return ListSetCapacity(&list->_list, itemCount);
}

SB_INTERNAL void SBAttributeListInsertItem(SBAttributeListRef list, SBUInteger itemIndex,
    SBAttributeID attributeID, const void *attributeValue)
{
    SBAttributeRegistryRef registry = list->registry;
    const void *retainedValue;
    SBAttributeItem *attributeItem;

    /* The list MUST be bound to a registry before items are inserted. */
    SBAssert(registry != NULL);

    retainedValue = SBAttributeRegistryRetainAttribute(registry, attributeValue);

    ListReserveRange(&list->_list, itemIndex, 1);
    attributeItem = ListGetPtr(&list->_list, itemIndex);
    SBAttributeItemSet(attributeItem, attributeID, retainedValue, registry->valueSize);
}

SB_INTERNAL void SBAttributeListReplaceItemValue(SBAttributeListRef list, SBUInteger itemIndex,
    const void *attributeValue)
{
    SBAttributeRegistryRef registry = list->registry;
    const void *retainedValue;
    SBAttributeItem *attributeItem;

    /* Retain the new value before releasing the previous one, as both may be the same */
    retainedValue = SBAttributeRegistryRetainAttribute(registry, attributeValue);
    ReleaseItemValue(list, itemIndex);

    attributeItem = ListGetPtr(&list->_list, itemIndex);
    SBAttributeItemSetValue(attributeItem, retainedValue, registry->valueSize);
}

SB_INTERNAL void SBAttributeListRemoveItem(SBAttributeListRef list, SBUInteger itemIndex)
{
    ReleaseItemValue(list, itemIndex);
    ListRemoveAt(&list->_list, itemIndex);
}

SB_INTERNAL SBUInteger SBAttributeListBinarySearchIndex(SBAttributeListRef list,
    SBAttributeID attributeID, SBBoolean *isItemFound)
{
    SBUInteger lowIndex = 0;
    SBUInteger highIndex = list->_list.count;

    *isItemFound = SBFalse;

    while (lowIndex < highIndex) {
        SBUInteger midIndex = lowIndex + (highIndex - lowIndex) / 2;
        const SBAttributeItem *attributeItem = ListGetPtr(&list->_list, midIndex);

        if (attributeItem->attributeID < attributeID) {
            lowIndex = midIndex + 1;
        } else if (attributeItem->attributeID > attributeID) {
            highIndex = midIndex;
        } else {
            *isItemFound = SBTrue;
            lowIndex = midIndex;
            break;
        }
    }

    return lowIndex;
}

SBAttributeListRef SBAttributeListCreate(void)
{
    const SBUInteger size = sizeof(SBAttributeList);
    void *pointer = NULL;
    SBAttributeListRef list = NULL;

    list = ObjectCreate(&size, 1, &pointer, &FinalizeAttributeList);

    if (list) {
        SBUInteger itemSize = GetItemSize(0);

        list->registry = NULL;
        ListInitialize(&list->_list, itemSize);
    }

    return list;
}

void SBAttributeListClear(SBAttributeListRef list)
{
    ReleaseAllItems(list);
}

SBUInteger SBAttributeListGetCount(SBAttributeListRef list)
{
    return list->_list.count;
}

const SBAttributeItem *SBAttributeListGetItem(SBAttributeListRef list, SBUInteger index)
{
    /* Index MUST be valid. */
    SBAssert(index < list->_list.count);

    return ListGetPtr(&list->_list, index);
}

const void *SBAttributeListGetValue(SBAttributeListRef list, SBAttributeID attributeID)
{
    const void *attributeValue = NULL;
    SBBoolean isItemFound;
    SBUInteger itemIndex;

    itemIndex = SBAttributeListBinarySearchIndex(list, attributeID, &isItemFound);

    if (isItemFound) {
        const SBAttributeItem *attributeItem = ListGetPtr(&list->_list, itemIndex);

        attributeValue = SBAttributeItemGetValuePtr(attributeItem);
    }

    return attributeValue;
}

SBAttributeListRef SBAttributeListRetain(SBAttributeListRef list)
{
    return ObjectRetain((ObjectRef)list);
}

void SBAttributeListRelease(SBAttributeListRef list)
{
    ObjectRelease((ObjectRef)list);
}

#endif
