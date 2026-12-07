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
 * Creates a new, independently-retained attribute list bound to `registry`.
 *
 * The returned list is a genuine `ObjectCreate`-backed object (unlike, for example,
 * `SBUniformRun.attributes`, which is a borrowed view) — callers may retain/release it via
 * `SBAttributeListRetain`/`SBAttributeListRelease`. Its finalizer releases every remaining item's
 * value through `registry` before freeing the underlying storage.
 */
SB_INTERNAL SBAttributeListRef SBAttributeListCreate(SBAttributeRegistryRef registry);

#define SBAttributeListSize(list_)                          \
    ((list_)->_list.count)

#define SBAttributeListGetAt(list_, index_)                 \
    ListGetPtr(&(list_)->_list, index_)

/**
 * Inserts a new item at `index`, retaining `value` through the list's own registry.
 */
SB_INTERNAL void SBAttributeListInsertItem(SBAttributeListRef list, SBUInteger index,
    SBAttributeID attributeID, const void *value);

/**
 * Replaces the value of the item at `index`, retaining `value` and releasing the item's previous
 * value, both through the list's own registry.
 */
SB_INTERNAL void SBAttributeListReplaceItemValue(SBAttributeListRef list, SBUInteger index,
    const void *value);

/**
 * Removes the item at `index`, releasing its value through the list's own registry.
 */
SB_INTERNAL void SBAttributeListRemoveItem(SBAttributeListRef list, SBUInteger index);

/**
 * Removes all items, releasing each one's value through the list's own registry.
 */
SB_INTERNAL void SBAttributeListClear(SBAttributeListRef list);

/**
 * Finds the index where an attribute with the specified ID is located or should be inserted.
 */
SB_INTERNAL SBUInteger SBAttributeListBinarySearchIndex(SBAttributeListRef list,
    SBAttributeID attributeID, SBBoolean *itemFound);

#endif

#endif
