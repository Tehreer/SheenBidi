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

#ifndef _SB_INTERNAL_ATTRIBUTE_LIST_H
#define _SB_INTERNAL_ATTRIBUTE_LIST_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBAttributeList.h>
#include <SheenBidi/SBAttributeRegistry.h>

#include <Core/List.h>
#include <Core/Object.h>

typedef struct _SBAttributeList {
    ObjectBase _base;
    SBAttributeRegistryRef registry;
    List _list;
} SBAttributeList;

/**
 * Creates a new attribute list already bound to `registry`.
 */
SB_INTERNAL SBAttributeListRef SBAttributeListCreateWithRegistry(SBAttributeRegistryRef registry);

/**
 * Binds a list to `registry`. If the list is bound to another registry, its items are released
 * through that registry first, and its storage is reset when the item size changes. Does nothing
 * if the list is already bound to `registry`.
 */
SB_INTERNAL void SBAttributeListBindRegistry(SBAttributeListRef list,
    SBAttributeRegistryRef registry);

#define SBAttributeListSize(list_)                          \
    ((list_)->_list.count)

#define SBAttributeListGetAt(list_, index_)                 \
    ListGetPtr(&(list_)->_list, index_)

/**
 * Makes room for `itemCount` items, so that inserting them cannot fail.
 */
SB_INTERNAL SBBoolean SBAttributeListReserve(SBAttributeListRef list, SBUInteger itemCount);

/**
 * Inserts a new item at `itemIndex`, retaining `attributeValue` through the list's own registry.
 */
SB_INTERNAL void SBAttributeListInsertItem(SBAttributeListRef list, SBUInteger itemIndex,
    SBAttributeID attributeID, const void *attributeValue);

/**
 * Replaces the value of the item at `itemIndex`, retaining the new value and releasing the old.
 */
SB_INTERNAL void SBAttributeListReplaceItemValue(SBAttributeListRef list, SBUInteger itemIndex,
    const void *attributeValue);

/**
 * Removes the item at `itemIndex`, releasing its value through the list's own registry.
 */
SB_INTERNAL void SBAttributeListRemoveItem(SBAttributeListRef list, SBUInteger itemIndex);

/**
 * Finds the index where an attribute with the specified ID is located or should be inserted.
 */
SB_INTERNAL SBUInteger SBAttributeListBinarySearchIndex(SBAttributeListRef list,
    SBAttributeID attributeID, SBBoolean *isItemFound);

#endif

#endif
