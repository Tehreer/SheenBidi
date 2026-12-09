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
#include <stdlib.h>
#include <string.h>

#include <Core/Object.h>

#include "SBAttributeRegistry.h"

static int NameEntryComparison(const void *firstEntry, const void *secondEntry)
{
    const AttributeNameEntry *firstNameEntry = firstEntry;
    const AttributeNameEntry *secondNameEntry = secondEntry;

    return strcmp(firstNameEntry->name, secondNameEntry->name);
}

/**
 * Returns the combined length of all names, each with its terminating null character.
 */
static SBUInteger CountCombinedNamesLength(const SBAttributeInfo *attributeInfos,
    SBUInteger attributeCount)
{
    SBUInteger combinedLength = 0;
    SBUInteger attributeIndex;

    for (attributeIndex = 0; attributeIndex < attributeCount; attributeIndex++) {
        SBUInteger nameLength = strlen(attributeInfos[attributeIndex].name);

        combinedLength += nameLength + 1;
    }

    return combinedLength;
}

#define ATTRIBUTE_REGISTRY  0
#define ATTRIBUTE_INFOS     1
#define NAME_ENTRIES        2
#define ATTRIBUTE_NAMES     3
#define COUNT               4

static SBAttributeRegistry *AllocateAttributeRegistry(SBUInteger attributeCount,
    SBUInteger namesLength, char **namesPointer)
{
    void *pointers[COUNT] = { NULL };
    SBUInteger sizes[COUNT] = { 0 };
    SBAttributeRegistry *attributeRegistry;

    sizes[ATTRIBUTE_REGISTRY] = sizeof(SBAttributeRegistry);
    sizes[ATTRIBUTE_INFOS]    = sizeof(SBAttributeInfo) * attributeCount;
    sizes[NAME_ENTRIES]       = sizeof(AttributeNameEntry) * attributeCount;
    sizes[ATTRIBUTE_NAMES]    = namesLength;

    attributeRegistry = ObjectCreate(sizes, COUNT, pointers, NULL);

    if (attributeRegistry) {
        attributeRegistry->attributeInfos = pointers[ATTRIBUTE_INFOS];
        attributeRegistry->nameEntries = pointers[NAME_ENTRIES];
        *namesPointer = pointers[ATTRIBUTE_NAMES];
    }

    return attributeRegistry;
}

#undef ATTRIBUTE_REGISTRY
#undef ATTRIBUTE_INFOS
#undef NAME_ENTRIES
#undef ATTRIBUTE_NAMES
#undef COUNT

SB_INTERNAL const void *SBAttributeRegistryRetainAttribute(SBAttributeRegistryRef registry,
    const void *attributeValue)
{
    SBAttributeValueRetainFunc retainFunc = registry->_valueProtocol.retain;
    const void *retainedValue = attributeValue;

    if (retainFunc) {
        retainedValue = retainFunc(attributeValue);
    }

    return retainedValue;
}

SB_INTERNAL void SBAttributeRegistryReleaseAttribute(SBAttributeRegistryRef registry,
    const void *attributeValue)
{
    SBAttributeValueReleaseFunc releaseFunc = registry->_valueProtocol.release;

    if (releaseFunc) {
        releaseFunc(attributeValue);
    }
}

SB_INTERNAL SBBoolean SBAttributeRegistryIsEqualAttribute(SBAttributeRegistryRef registry,
    const void *firstValue, const void *secondValue)
{
    SBAttributeValueEqualFunc equalFunc = registry->_valueProtocol.equal;
    SBBoolean isEqual;

    if (equalFunc) {
        isEqual = equalFunc(firstValue, secondValue);
    } else {
        isEqual = (memcmp(firstValue, secondValue, registry->valueSize) == 0);
    }

    return isEqual;
}

SB_INTERNAL const SBAttributeInfo *SBAttributeRegistryGetInfoReference(
    SBAttributeRegistryRef registry, SBAttributeID attributeID)
{
    const SBAttributeInfo *attributeInfo = NULL;

    if (attributeID != SBAttributeIDNone && attributeID <= registry->count) {
        attributeInfo = &registry->attributeInfos[attributeID - 1];
    }

    return attributeInfo;
}

SBAttributeRegistryRef SBAttributeRegistryCreate(const SBAttributeInfo *attributeInfos,
    SBUInteger count, SBUInt8 valueSize, const SBAttributeValueProtocol *valueProtocol)
{
    SBUInteger namesLength = CountCombinedNamesLength(attributeInfos, count);
    char *namesPointer;
    SBAttributeRegistry *attributeRegistry;

    attributeRegistry = AllocateAttributeRegistry(count, namesLength, &namesPointer);

    if (attributeRegistry) {
        SBAttributeInfo *storedInfos = attributeRegistry->attributeInfos;
        AttributeNameEntry *nameEntries = attributeRegistry->nameEntries;
        SBUInteger attributeIndex;

        for (attributeIndex = 0; attributeIndex < count; attributeIndex++) {
            const SBAttributeInfo *sourceInfo = &attributeInfos[attributeIndex];
            SBUInteger nameLength = strlen(sourceInfo->name);

            memcpy(namesPointer, sourceInfo->name, nameLength + 1);

            storedInfos[attributeIndex].name = namesPointer;
            storedInfos[attributeIndex].group = sourceInfo->group;
            storedInfos[attributeIndex].scope = sourceInfo->scope;

            nameEntries[attributeIndex].name = namesPointer;
            nameEntries[attributeIndex].attributeID = attributeIndex + 1;

            namesPointer += nameLength + 1;
        }

        attributeRegistry->count = count;
        attributeRegistry->valueSize = valueSize;

        if (valueProtocol) {
            attributeRegistry->_valueProtocol = *valueProtocol;
        } else {
            attributeRegistry->_valueProtocol.equal = NULL;
            attributeRegistry->_valueProtocol.retain = NULL;
            attributeRegistry->_valueProtocol.release = NULL;
        }

        if (count > 0) {
            qsort(nameEntries, count, sizeof(AttributeNameEntry), NameEntryComparison);
        }
    }

    return attributeRegistry;
}

SBBoolean SBAttributeRegistryGetAttributeInfo(SBAttributeRegistryRef registry,
    SBAttributeID attributeID, SBAttributeInfo *attributeInfo)
{
    SBBoolean isFound = SBFalse;
    const SBAttributeInfo *storedInfo = SBAttributeRegistryGetInfoReference(registry, attributeID);

    if (storedInfo) {
        *attributeInfo = *storedInfo;
        isFound = SBTrue;
    }

    return isFound;
}

SBAttributeID SBAttributeRegistryGetAttributeID(SBAttributeRegistryRef registry, const char *name)
{
    const AttributeNameEntry *nameEntries = registry->nameEntries;
    SBUInteger lowIndex = 0;
    SBUInteger highIndex = registry->count;
    SBAttributeID attributeID = SBAttributeIDNone;

    /* Binary search over the entries, which are sorted by name */
    while (lowIndex < highIndex) {
        SBUInteger midIndex = lowIndex + (highIndex - lowIndex) / 2;
        int comparison = strcmp(name, nameEntries[midIndex].name);

        if (comparison < 0) {
            highIndex = midIndex;
        } else if (comparison > 0) {
            lowIndex = midIndex + 1;
        } else {
            attributeID = nameEntries[midIndex].attributeID;
            break;
        }
    }

    return attributeID;
}

SBAttributeRegistryRef SBAttributeRegistryRetain(SBAttributeRegistryRef registry)
{
    return ObjectRetain((ObjectRef)registry);
}

void SBAttributeRegistryRelease(SBAttributeRegistryRef registry)
{
    ObjectRelease((ObjectRef)registry);
}

#endif
