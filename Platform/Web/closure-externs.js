//
//  Created by ktiays on 2026/11/17.
//  Copyright (c) 2026 ktiays. All rights reserved.
//

/**
 * @fileoverview Closure Compiler externs for the Morphglass browser host page contract
 * (Platform/Web/include/MorphglassCanvasHost.h) and cross-EM_JS canvas/segmentation bridges.
 * @externs
 */

/** @type {string|undefined} */
var morphglassAppearance;

/** @type {{top: (number|undefined), left: (number|undefined), bottom: (number|undefined), right: (number|undefined)}|undefined} */
var morphglassSafeAreaInsets;

/** @type {number|undefined} */
var morphglassDisplayCornerRadius;

/** @type {function(string): void|undefined} */
var morphglassStatusBarStyle;

/** @type {function(string, boolean): void|undefined} */
var morphglassHostStatus;

/** @type {!Array<!Array<number>>|undefined} */
var morphglassWheelLog;

/** @type {?MediaQueryList|undefined} */
var morphglassDarkSchemeQuery;

/** @type {function(boolean): void|undefined} */
HTMLCanvasElement.prototype.morphglassSetPrefersDrawnPointer;

/** @type {function(boolean, boolean, boolean, number, number, number): void|undefined} */
HTMLCanvasElement.prototype.morphglassSetTextInput;

/** @type {!HTMLInputElement|undefined} */
HTMLCanvasElement.prototype.morphglassTextInput;

/** @type {{root: !HTMLDivElement, live: !HTMLDivElement, elements: !Map<string, !HTMLDivElement>, focus: string, moves: boolean}|undefined} */
HTMLCanvasElement.prototype.morphglassAccessibility;

/** @type {{canvas: !OffscreenCanvas, context: !OffscreenCanvasRenderingContext2D}|undefined} */
var morphglassPathCanvas;

/** @type {{canvas: !OffscreenCanvas, context: !OffscreenCanvasRenderingContext2D}|undefined} */
var galleryCanvas;

/** @type {!Array<?{element: !HTMLVideoElement, context: ?OffscreenCanvasRenderingContext2D, fresh: boolean, whole: boolean, loading: boolean, address: string}>|undefined} */
var morphglassVideos;

/**
 * @type {{
 *   fonts: !Array<string>,
 *   measureContext: ?OffscreenCanvasRenderingContext2D,
 *   measureFont: number,
 *   measureSpacing: string,
 *   drawCanvas: ?OffscreenCanvas,
 *   drawContext: ?OffscreenCanvasRenderingContext2D,
 *   graphemes: ?,
 *   words: ?,
 *   string: function(number, number): string,
 *   spacing: function(number): string,
 *   measurer: function(): !OffscreenCanvasRenderingContext2D,
 *   isSpace: function(number): boolean,
 *   isIdeographic: function(number): boolean,
 *   closing: string,
 *   opening: string,
 *   breaks: function(number, number, boolean): boolean
 * }|undefined}
 */
var typesetCanvas;

/** @type {boolean|undefined} */
Object.prototype.unadjustedMovement;

/** @type {boolean|undefined} */
Object.prototype.willReadFrequently;

/** @type {number|undefined} */
WheelEvent.prototype.wheelDeltaX;

/** @type {number|undefined} */
WheelEvent.prototype.wheelDeltaY;

/** @type {number|undefined} */
Event.prototype.scale;

/** @type {number|undefined} */
Event.prototype.rotation;

/**
 * @constructor
 * @param {string=} locales
 * @param {{granularity: (string|undefined)}=} options
 */
Intl.Segmenter = function(locales, options) {};

/**
 * @param {string} input
 * @return {!Iterable<{segment: string, index: number, isWordLike: (boolean|undefined)}>}
 */
Intl.Segmenter.prototype.segment = function(input) {};
