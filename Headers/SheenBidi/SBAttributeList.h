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

#ifndef _SHEENBIDI_ATTRIBUTE_LIST_H
#define _SHEENBIDI_ATTRIBUTE_LIST_H

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBBase.h>

#if SB_TEXT_API_SUPPORTED

SB_EXTERN_C_BEGIN

/**
 * A reference to a mutable list of attributes, sorted by attribute ID.
 *
 * Lists are created by the caller and filled by `SBTextGetEffectiveAttributes`. A list has no
 * attribute registry until a text first fills it. From then on it retains the registry of that
 * text, and uses it to retain, release and compare values. Filling it from a text with a different
 * registry releases the previous values through the previous registry and binds the list to the
 * new one.
 */
typedef struct _SBAttributeList *SBAttributeListRef;

/**
 * Creates an empty attribute list. The list can be filled any number of times; it keeps its
 * storage between fills and only allocates when it has to grow.
 *
 * @return
 *      A reference to an attribute list object, or `NULL` on failure.
 */
SB_PUBLIC SBAttributeListRef SBAttributeListCreate(void);

/**
 * Removes all attributes from a list, releasing their values. The list keeps its storage and its
 * registry, and can be filled again.
 *
 * @param list
 *      The attribute list to clear.
 */
SB_PUBLIC void SBAttributeListClear(SBAttributeListRef list);

/**
 * Returns the number of attributes in the list.
 *
 * @param list
 *      The attribute list to query.
 * @return
 *      The total count of attributes currently stored in the list.
 */
SB_PUBLIC SBUInteger SBAttributeListGetCount(SBAttributeListRef list);

/**
 * Returns a pointer to the attribute item located at the given index in the list.
 *
 * @param list
 *      The attribute list to retrieve from.
 * @param index
 *      The zero-based index of the item to retrieve. Must be less than the count returned by
 *      `SBAttributeListGetCount`.
 * @return
 *      A pointer to the attribute item at the specified index. It is valid until the list is next
 *      filled, cleared or released.
 */
SB_PUBLIC const SBAttributeItem *SBAttributeListGetItem(SBAttributeListRef list, SBUInteger index);

/**
 * Returns the value of an attribute in the list.
 *
 * @param list
 *      The attribute list to search.
 * @param attributeID
 *      The ID of the attribute to find.
 * @return
 *      A pointer to the bytes of the value, or `NULL` if the list doesn't contain the attribute.
 *      It is valid until the list is next filled, cleared or released.
 */
SB_PUBLIC const void *SBAttributeListGetValue(SBAttributeListRef list, SBAttributeID attributeID);

/**
 * Increases the reference count of the attribute list. Each call to retain must be balanced with a
 * call to release.
 *
 * @param list
 *      The attribute list to retain.
 * @return
 *      The same list, after retention.
 */
SB_PUBLIC SBAttributeListRef SBAttributeListRetain(SBAttributeListRef list);

/**
 * Decreases the reference count of the attribute list. When the reference count reaches zero, the
 * list releases its attribute values and its registry, and frees its internal storage.
 *
 * @param list
 *      The attribute list to release.
 */
SB_PUBLIC void SBAttributeListRelease(SBAttributeListRef list);

SB_EXTERN_C_END

#endif

#endif
