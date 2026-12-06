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

#ifndef _SB_INTERNAL_ATTRIBUTE_INFO_H
#define _SB_INTERNAL_ATTRIBUTE_INFO_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <string.h>
#include <SheenBidi/SBAttributeInfo.h>

#define SBAttributeItemGetValuePtr(item)                \
    ((void *)(&(item)->attributeID + 1))

#define SBAttributeItemSetValue(item, valuePtr, size)   \
    memcpy(SBAttributeItemGetValuePtr(item), valuePtr, size)

#define SBAttributeItemSet(item, id, valuePtr, size)    \
do {                                                    \
    (item)->attributeID = (id);                         \
    SBAttributeItemSetValue(item, valuePtr, size);      \
} while (0)

/**
 * Checks that a filter, which may be `NULL`, doesn't combine an attribute ID with a group.
 */
#define SBAttributeFilterIsValid(filter)                \
    (!(filter) || (filter)->attributeID == SBAttributeIDNone \
        || (filter)->group == SBAttributeGroupNone)

#endif

#endif
