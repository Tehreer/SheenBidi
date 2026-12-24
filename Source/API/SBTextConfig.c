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

#include <API/SBAttributeList.h>
#include <API/SBAttributeRegistry.h>
#include <Core/Object.h>
#include <Text/AttributeDictionary.h>

#include "SBTextConfig.h"

static void FinalizeTextConfig(ObjectRef object)
{
    SBTextConfigRef config = object;

    if (config->attributeRegistry) {
        SBAttributeRegistryRelease(config->attributeRegistry);
    }
    if (config->defaultAttributes) {
        SBAttributeListRelease(config->defaultAttributes);
    }
}

/**
 * Creates the list of the default values of a registry's attributes, returning `NULL` on failure.
 */
static SBAttributeListRef CreateDefaultAttributes(SBAttributeRegistryRef attributeRegistry,
    const SBDefaultAttribute *defaultAttributes, SBUInteger defaultAttributeCount)
{
    SBAttributeListRef attributeList = SBAttributeListCreateWithRegistry(attributeRegistry);

    /* Make room for all of them at once, so that adding them cannot fail */
    if (attributeList && !SBAttributeListReserve(attributeList, defaultAttributeCount)) {
        SBAttributeListRelease(attributeList);
        attributeList = NULL;
    }

    if (attributeList) {
        AttributeDictionary attributeDictionary;
        SBUInteger defaultIndex;

        AttributeDictionaryInitializeWithList(&attributeDictionary, attributeList);

        for (defaultIndex = 0; defaultIndex < defaultAttributeCount; defaultIndex++) {
            const SBDefaultAttribute *defaultAttribute = &defaultAttributes[defaultIndex];
            SBAttributeID attributeID = defaultAttribute->attributeID;

            if (SBAttributeRegistryGetInfoReference(attributeRegistry, attributeID)) {
                AttributeDictionaryPut(&attributeDictionary, attributeID, defaultAttribute->value);
            }
        }

        AttributeDictionaryFinalize(&attributeDictionary);
    }

    return attributeList;
}

SBTextConfigRef SBTextConfigCreate(void)
{
    const SBUInteger size = sizeof(SBTextConfig);
    void *pointer = NULL;
    SBTextConfigRef config;

    config = ObjectCreate(&size, 1, &pointer, &FinalizeTextConfig);

    if (config) {
        config->attributeRegistry = NULL;
        config->defaultAttributes = NULL;
        config->baseLevel = SBLevelDefaultLTR;
        SBTextConfigSetParagraphUserInfoProtocol(config, NULL, NULL);
    }

    return config;
}

SBBoolean SBTextConfigSetAttributeRegistry(SBTextConfigRef config,
    SBAttributeRegistryRef attributeRegistry, const SBDefaultAttribute *defaultAttributes,
    SBUInteger defaultAttributeCount)
{
    SBAttributeListRef attributeList = NULL;
    SBBoolean isSet = SBTrue;

    if (attributeRegistry && defaultAttributeCount > 0) {
        attributeList = CreateDefaultAttributes(attributeRegistry, defaultAttributes,
            defaultAttributeCount);
        isSet = (attributeList != NULL);

        /* A list is kept only if it has a default, as equality relies on it */
        if (attributeList && SBAttributeListSize(attributeList) == 0) {
            SBAttributeListRelease(attributeList);
            attributeList = NULL;
        }
    }

    if (isSet) {
        /* Retain the new registry before releasing the previous one, as both may be the same */
        if (attributeRegistry) {
            SBAttributeRegistryRetain(attributeRegistry);
        }
        if (config->attributeRegistry) {
            SBAttributeRegistryRelease(config->attributeRegistry);
        }
        if (config->defaultAttributes) {
            SBAttributeListRelease(config->defaultAttributes);
        }

        config->attributeRegistry = attributeRegistry;
        config->defaultAttributes = attributeList;
    }

    return isSet;
}

void SBTextConfigSetBaseLevel(SBTextConfigRef config, SBLevel baseLevel)
{
    config->baseLevel = baseLevel;
}

void SBTextConfigSetParagraphUserInfoProtocol(SBTextConfigRef config,
    const SBParagraphUserInfoProtocol *protocol, void *context)
{
    if (protocol) {
        config->userInfoProtocol = *protocol;
    } else {
        config->userInfoProtocol.provide = NULL;
        config->userInfoProtocol.retain = NULL;
        config->userInfoProtocol.release = NULL;
    }

    config->userInfoContext = context;
}

SBTextConfigRef SBTextConfigRetain(SBTextConfigRef config)
{
    return ObjectRetain((ObjectRef)config);
}

void SBTextConfigRelease(SBTextConfigRef config)
{
    ObjectRelease((ObjectRef)config);
}

#endif
