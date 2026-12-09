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

#ifndef _SB_INTERNAL_ATTRIBUTE_REGISTRY_H
#define _SB_INTERNAL_ATTRIBUTE_REGISTRY_H

#include <API/SBBase.h>

#if SB_TEXT_API_SUPPORTED

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeRegistry.h>

#include <Core/Object.h>

/**
 * An entry of the table that maps attribute names to their IDs, kept sorted by name.
 */
typedef struct _AttributeNameEntry {
    const char *name;
    SBAttributeID attributeID;
} AttributeNameEntry;

typedef struct _SBAttributeRegistry {
    ObjectBase _base;
    SBAttributeInfo *attributeInfos;    /**< Infos in the caller's order; index is `ID - 1`. */
    AttributeNameEntry *nameEntries;    /**< Name table sorted by name. */
    SBUInteger count;
    SBUInt8 valueSize;
    SBAttributeValueProtocol _valueProtocol;
} SBAttributeRegistry;

/**
 * Retains an attribute value through the registry's value protocol, if it has a retain function,
 * returning the value to store.
 */
SB_INTERNAL const void *SBAttributeRegistryRetainAttribute(SBAttributeRegistryRef registry,
    const void *attributeValue);

/**
 * Releases an attribute value through the registry's value protocol, if it has a release function.
 */
SB_INTERNAL void SBAttributeRegistryReleaseAttribute(SBAttributeRegistryRef registry,
    const void *attributeValue);

/**
 * Compares two attribute values through the registry's value protocol, falling back to comparing
 * `valueSize` bytes.
 */
SB_INTERNAL SBBoolean SBAttributeRegistryIsEqualAttribute(SBAttributeRegistryRef registry,
    const void *firstValue, const void *secondValue);

/**
 * Returns the stored info of an attribute, or `NULL` if the ID does not exist in the registry.
 */
SB_INTERNAL const SBAttributeInfo *SBAttributeRegistryGetInfoReference(
    SBAttributeRegistryRef registry, SBAttributeID attributeID);

#endif

#endif
