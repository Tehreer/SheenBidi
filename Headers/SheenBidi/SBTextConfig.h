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

#ifndef _SHEENBIDI_TEXT_CONFIG_H
#define _SHEENBIDI_TEXT_CONFIG_H

#include <SheenBidi/SBAttributeInfo.h>
#include <SheenBidi/SBAttributeRegistry.h>
#include <SheenBidi/SBBase.h>
#include <SheenBidi/SBTextType.h>

#if SB_TEXT_API_SUPPORTED

SB_EXTERN_C_BEGIN

/**
 * Opaque reference to a configuration object required for text creation.
 */
typedef struct _SBTextConfig *SBTextConfigRef;

/**
 * An attribute that the code units of a text have where the attribute is not set.
 */
typedef struct _SBDefaultAttribute {
    /**
     * The ID of the attribute.
     */
    SBAttributeID attributeID;
    /**
     * Pointer to the bytes of the value, as for `SBTextSetAttribute`.
     */
    const void *value;
} SBDefaultAttribute;

/**
 * Function type for supplying the user info of a paragraph whose user info is unset, either because
 * the paragraph is new or because an edit invalidated it.
 *
 * Within a batch of edits, it is called once per paragraph when the batch ends, after the paragraph
 * is analyzed.
 *
 * @param text
 *      The text owning the paragraph. It must not be modified by this function.
 * @param paragraphOffset
 *      The index to the first code unit of the paragraph.
 * @param paragraphLength
 *      The number of code units covering the length of the paragraph.
 * @param context
 *      The context pointer given to `SBTextConfigSetParagraphUserInfoProtocol`.
 * @return
 *      The user info to store, passed through `retain` if the protocol has one.
 */
typedef const void *(*SBParagraphUserInfoProvideFunc)(SBTextRef text,
    SBUInteger paragraphOffset, SBUInteger paragraphLength, void *context);

/**
 * Function type for retaining the user info of a paragraph before it is stored.
 *
 * @param userInfo
 *      The user info to retain.
 * @return
 *      The user info to store.
 */
typedef const void *(*SBParagraphUserInfoRetainFunc)(const void *userInfo);

/**
 * Function type for releasing the user info of a paragraph that is no longer stored.
 *
 * @param userInfo
 *      The user info to release.
 */
typedef void (*SBParagraphUserInfoReleaseFunc)(const void *userInfo);

/**
 * Set of functions managing the user info of paragraphs. All are optional.
 */
typedef struct _SBParagraphUserInfoProtocol {
    /**
     * Supplies the user info of a paragraph whose user info is unset. If `NULL`, the user info of
     * paragraphs stays unset.
     */
    SBParagraphUserInfoProvideFunc provide;
    /**
     * Retains a user info before it is stored. If `NULL`, user infos are stored as they are.
     */
    SBParagraphUserInfoRetainFunc retain;
    /**
     * Releases a user info that is no longer stored. If `NULL`, nothing is done.
     */
    SBParagraphUserInfoReleaseFunc release;
} SBParagraphUserInfoProtocol;

/**
 * Creates an empty text config instance.
 *
 * @return
 *      A reference to the text config instance, or `NULL` on failure.
 * @note
 *      A text created with a config that has no attribute registry cannot hold attributes. The base
 *      level defaults to `SBLevelDefaultLTR` until changed via `SBTextConfigSetBaseLevel`.
 */
SB_PUBLIC SBTextConfigRef SBTextConfigCreate(void);

/**
 * Sets the attribute registry used by any text created with this config, along with the default
 * values of its attributes. Each call replaces both.
 *
 * An attribute that is not set on a text has its default value. The defaults of a text are fixed
 * when it is created.
 *
 * @param config
 *      The text config object.
 * @param attributeRegistry
 *      Attribute registry reference; the text config retains it, releasing any registry
 *      previously set. Can be `NULL` for texts without attributes.
 * @param defaultAttributes
 *      The default values, or `NULL` if `defaultAttributeCount` is zero. Each value is retained
 *      through the registry's value protocol, if it has a retain function, and then copied. An
 *      attribute that the registry does not have is skipped, and the last one of an ID wins. They
 *      are ignored without a registry.
 * @param defaultAttributeCount
 *      The number of default values.
 * @return
 *      `SBTrue` if the registry and the defaults were set, or `SBFalse` if the defaults could not
 *      be stored, in which case the config is left unchanged.
 */
SB_PUBLIC SBBoolean SBTextConfigSetAttributeRegistry(SBTextConfigRef config,
    SBAttributeRegistryRef attributeRegistry, const SBDefaultAttribute *defaultAttributes,
    SBUInteger defaultAttributeCount);

/**
 * Sets the base paragraph level policy for newly created texts.
 *
 * @param config
 *      The text config object.
 * @param baseLevel
 *      `SBLevelDefaultLTR`, `SBLevelDefaultRTL`, or a concrete level.
 */
SB_PUBLIC void SBTextConfigSetBaseLevel(SBTextConfigRef config, SBLevel baseLevel);

/**
 * Sets the functions managing the user info of paragraphs, for any text created with this config.
 *
 * The functions are fixed when a text is created, so that no paragraph of the text goes without
 * user info. There is no way to change them on an existing text.
 *
 * @param config
 *      The text config object.
 * @param protocol
 *      The functions to use; copied. Can be `NULL` to leave the user info of paragraphs unset.
 * @param context
 *      A context pointer passed to the `provide` function of `protocol`.
 */
SB_PUBLIC void SBTextConfigSetParagraphUserInfoProtocol(SBTextConfigRef config,
    const SBParagraphUserInfoProtocol *protocol, void *context);

/**
 * Increments the reference count of a text config object.
 *
 * @param config
 *      The text config object whose reference count will be incremented.
 * @return
 *      The same text config object passed in as the parameter.
 */
SB_PUBLIC SBTextConfigRef SBTextConfigRetain(SBTextConfigRef config);

/**
 * Decrements the reference count of a text config object. The object will be deallocated when
 * its reference count reaches zero.
 *
 * @param config
 *      The text config object whose reference count will be decremented.
 */
SB_PUBLIC void SBTextConfigRelease(SBTextConfigRef config);

SB_EXTERN_C_END

#endif

#endif
