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

#ifndef _SHEENBIDI_ATTRIBUTE_INFO_H
#define _SHEENBIDI_ATTRIBUTE_INFO_H

#include <SheenBidi/SBBase.h>

#if SB_TEXT_API_SUPPORTED

SB_EXTERN_C_BEGIN

enum {
    SBAttributeIDNone = 0           /**< No Attribute */
};
/**
 * Opaque numeric identifier assigned by the registry to an attribute.
 *
 * Attribute IDs are used everywhere in the API to refer to known attributes; clients can fetch
 * metadata via the attribute registry.
 */
typedef SBUInteger SBAttributeID;

enum {
    SBAttributeGroupNone = 0        /**< No special grouping; as a filter, every group. */
};
/**
 * Abstract grouping for attributes (e.g., shaping, paint, language).
 *
 * Groups can be used for filtering and coalescing strategies.
 */
typedef SBUInt8 SBAttributeGroup;

enum {
    SBAttributeScopeCharacter = 0,  /**< Applies only to the exact character range. */
    SBAttributeScopeParagraph = 1,  /**< Applies to entire paragraphs intersecting range. */
    SBAttributeScopeAny       = 0xFF /**< Used only as a filter: every scope. */
};
/**
 * Application scope for an attribute.
 */
typedef SBUInt8 SBAttributeScope;

/**
 * Function type for comparing two attribute values for equality.
 *
 * @param first
 *      Pointer to the bytes of the first attribute value.
 * @param second
 *      Pointer to the bytes of the second attribute value.
 * @return
 *      `SBTrue` if the values are equal, `SBFalse` otherwise.
 */
typedef SBBoolean (*SBAttributeValueEqualFunc)(const void *first, const void *second);

/**
 * Function type for retaining an attribute value before it is stored.
 *
 * @param value
 *      Pointer to the bytes of the attribute value to retain.
 * @return
 *      Pointer to the bytes to store, which are copied. Return `value` to store it unchanged.
 */
typedef const void *(*SBAttributeValueRetainFunc)(const void *value);

/**
 * Function type for releasing an attribute value that is no longer stored.
 *
 * @param value
 *      Pointer to the bytes of the attribute value to release.
 */
typedef void (*SBAttributeValueReleaseFunc)(const void *value);

/**
 * Set of functions managing the lifecycle and equality of attribute values. All are optional.
 */
typedef struct _SBAttributeValueProtocol {
    /**
     * Equality function. If `NULL`, the bytes of the values are compared.
     */
    SBAttributeValueEqualFunc equal;
    /**
     * Retain function. If `NULL`, values are stored as plain bytes.
     */
    SBAttributeValueRetainFunc retain;
    /**
     * Release function. If `NULL`, nothing is done when a value is no longer stored.
     */
    SBAttributeValueReleaseFunc release;
} SBAttributeValueProtocol;

/**
 * Public description of a registered attribute.
 */
typedef struct _SBAttributeInfo {
    /**
     * Null-terminated unique attribute name.
     */
    const char *name;
    /**
     * Abstract group used for filtering and run coalescing policies.
     */
    SBAttributeGroup group;
    /**
     * Application scope (character/paragraph).
     */
    SBAttributeScope scope;
} SBAttributeInfo;

/**
 * Selects a set of attributes.
 *
 * If `attributeID` is not `SBAttributeIDNone`, only that attribute is selected. In that case,
 * `group` must be `SBAttributeGroupNone`, and `scope` is ignored. Otherwise, every attribute
 * matching both `group` and `scope` is selected, where `SBAttributeGroupNone` matches every group
 * and `SBAttributeScopeAny` matches every scope.
 *
 * A zero-initialized filter selects every group, but only attributes of character scope, since
 * `SBAttributeScopeCharacter` is zero. Functions taking a pointer to a filter accept `NULL` to
 * select all attributes.
 */
typedef struct _SBAttributeFilter {
    SBAttributeID attributeID;      /**< The attribute to select, or `SBAttributeIDNone`. */
    SBAttributeGroup group;         /**< The group to select, or `SBAttributeGroupNone`. */
    SBAttributeScope scope;         /**< The scope to select, or `SBAttributeScopeAny`. */
} SBAttributeFilter;

/**
 * A stored attribute item with its ID and associated value.
 *
 * The attribute's value is not a member of this structure; it is stored immediately after
 * `attributeID` in memory, sized according to the `valueSize` passed to
 * `SBAttributeRegistryCreate`. Consumers typically reinterpret a pointer to `SBAttributeItem` as
 * a pointer to their own structure that mirrors this layout, with `attributeID` as the first
 * member followed by a value member of the matching size and type.
 */
typedef struct _SBAttributeItem {
    SBAttributeID attributeID;  /**< Attribute ID. */
} SBAttributeItem;

SB_EXTERN_C_END

#endif

#endif
