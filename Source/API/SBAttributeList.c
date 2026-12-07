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
 * Releases the value of every item through the list's registry, if the list is bound, and removes
 * all items while keeping the storage.
 */
static void ReleaseAllItems(SBAttributeListRef list)
{
    if (list->registry) {
        SBUInteger itemCount = list->_list.count;
        SBUInteger itemIndex;

        for (itemIndex = 0; itemIndex < itemCount; itemIndex++) {
            SBAttributeItem *item = ListGetPtr(&list->_list, itemIndex);
            SBAttributeRegistryReleaseAttribute(list->registry, SBAttributeItemGetValuePtr(item));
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
    SBAttributeListRef list = (SBAttributeListRef)object;

    ReleaseAllItems(list);

    if (list->registry) {
        SBAttributeRegistryRelease(list->registry);
    }

    ListFinalize(&list->_list);
}

SBAttributeListRef SBAttributeListCreate(void)
{
    const SBUInteger size = sizeof(SBAttributeList);
    void *pointer = NULL;
    SBAttributeListRef list = NULL;

    list = ObjectCreate(&size, 1, &pointer, &FinalizeAttributeList);

    if (list) {
        list->registry = NULL;
        ListInitialize(&list->_list, GetItemSize(0));
    }

    return list;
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

SB_INTERNAL void SBAttributeListInsertItem(SBAttributeListRef list, SBUInteger index,
    SBAttributeID attributeID, const void *value)
{
    SBAttributeRegistryRef registry = list->registry;
    const void *retainedValue;
    SBAttributeItem *item;

    /* The list MUST be bound to a registry before items are inserted. */
    SBAssert(registry != NULL);

    retainedValue = SBAttributeRegistryRetainAttribute(registry, value);

    ListReserveRange(&list->_list, index, 1);
    item = ListGetPtr(&list->_list, index);
    SBAttributeItemSet(item, attributeID, retainedValue, registry->valueSize);
}

SB_INTERNAL void SBAttributeListReplaceItemValue(SBAttributeListRef list, SBUInteger index,
    const void *value)
{
    SBAttributeRegistryRef registry = list->registry;
    SBAttributeItem *item = ListGetPtr(&list->_list, index);
    const void *retainedValue;

    /* Retain the new value before releasing the previous one, as both may be the same */
    retainedValue = SBAttributeRegistryRetainAttribute(registry, value);
    SBAttributeRegistryReleaseAttribute(registry, SBAttributeItemGetValuePtr(item));
    SBAttributeItemSetValue(item, retainedValue, registry->valueSize);
}

SB_INTERNAL void SBAttributeListRemoveItem(SBAttributeListRef list, SBUInteger index)
{
    SBAttributeItem *item = ListGetPtr(&list->_list, index);

    SBAttributeRegistryReleaseAttribute(list->registry, SBAttributeItemGetValuePtr(item));
    ListRemoveAt(&list->_list, index);
}

void SBAttributeListClear(SBAttributeListRef list)
{
    ReleaseAllItems(list);
}

SB_INTERNAL SBUInteger SBAttributeListBinarySearchIndex(SBAttributeListRef list,
    SBAttributeID attributeID, SBBoolean *itemFound)
{
    const List *innerList = &list->_list;

    *itemFound = SBFalse;

    if (innerList->data) {
        SBUInteger low = 0;
        SBUInteger high = innerList->count;

        while (low < high) {
            SBUInteger mid = low + (high - low) / 2;
            SBAttributeItem *item = ListGetPtr(innerList, mid);
            SBAttributeID id = item->attributeID;

            if (id == attributeID) {
                *itemFound = SBTrue;
                return mid;
            }

            if (id < attributeID) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }

        return low;
    }

    return 0;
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
    SBBoolean itemFound;
    SBUInteger itemIndex;

    itemIndex = SBAttributeListBinarySearchIndex(list, attributeID, &itemFound);

    if (itemFound) {
        SBAttributeItem *item = ListGetPtr(&list->_list, itemIndex);
        return SBAttributeItemGetValuePtr(item);
    }

    return NULL;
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
