#ifndef APAD_GUI_H
#define APAD_GUI_H

#include "apad_base_types.h"
#include "apad_memory.h"
#include "apad_maths.h"
#include "apad_string_args.h"

// ******************** Layouts ******************** //

struct ui_element_layout {
	f32 start;
	f32 size;
	f32 end;
	f32 center;
};

dll_import void 						  FreeUIElementLayouts(ui_element_layout* layouts);
dll_import ui_element_layout* // Will contain count number of elements
															GetUIElementLayouts( // Will place first and last elements against start and end respectively and will leave the same space between each element regardless of size
																									 f32 start, // Min boundary
																									 f32 end, 	// Max boundary
																									 ui8 count, // Number of sizes supplied
																									 ...);			// Sizes of each element

// ******************** Colours ******************** //

struct colour {
	struct {
		f32 f; // 0 -> 1.0
		ui8 i; // 0 -> 255
	} red;
	
	struct {
		f32 f; // 0 -> 1.0
		ui8 i; // 0 -> 255
	} green;
	
	struct {
		f32 f; // 0 -> 1.0
		ui8 i; // 0 -> 255
	} blue;
};

dll_import colour CreateColourUI8(ui8 r, ui8 g, ui8 b);
dll_import colour CreateColourF32(f32 r, f32 g, f32 b);
#define           UnpackColourUI8(_colour) (_colour).red.i, (_colour).green.i, (_colour).blue.i
#define           UnpackColourF32(_colour) (_colour).red.f, (_colour).green.f, (_colour).blue.f
dll_import f32    UI8ColourToF32(ui8 u);

// ******************** Buttons ******************** //

struct button {
	char* 		text; // Will not contain a null char
	f32       textHeight;
	rectangle rectangle;
	colour    highlightColour;
	f32       highlightAlpha;
};

dll_import button AllocateButton(f32 left, f32 bottom, f32 width, f32 height, 
																 string_args(text), f32 textHeight, // These two are optional e.g. to display custom text
																 ui8 highlightRed, ui8 highlightGreen, ui8 highlightBlue, f32 highlightAlpha);
struct win32_state;
dll_import bool 	ButtonClicked(button& b, win32_state& state);
dll_import void 	FreeButtonText(button& b); // Call only if text was supplied to AllocateButton()
dll_import bool   IsValid(button b);
dll_import void 	Render( // Will render the background highlight colour as well
												  button& b, 
												  ui8 		borderThickness, // Set to Null if no border wanted
												  vector  mousePos,
												  bool    renderText);
dll_export void   SetInvalid(button& b); // Does not free text

// ******************** Text body ******************** //

// Use these in bitwise operations with text_body.flags
const ui8 TextBodyFlagLetters = 		 1;
const ui8 TextBodyFlagBulletPoints = 1 << 1;
const ui8 TextBodyFlagNewlines = 		 1 << 2;
const ui8 TextBodyFlagLeftAligned =  1 << 3; // If not present text is assumed to be center-aligned

// Do not create copies as the memory pointed to by the memory_stack will be the same
struct text_body {
	memory_stack memory;
	rectangle    container;
	f32          textBorderOffset;
	f32          textHeight;
	ui16         maxLength; // Null == no limit
	ui8          flags;
};

dll_import text_body AllocateTextBody(f32  containerLeft, 
																			f32  containerBottom, 
																			f32  containerWidth, 
																			f32  textBorderOffset, 
																			f32  textHeight, 
																			ui16 maxLength, // Set to Null for no limit 
																			ui8  flags);
dll_import void 		 ClearText(text_body& tb); // Can call without checking GetTextLength() first
dll_import void 		 FreeText(text_body& tb);
dll_import char* 		 FindChar(char c, ui16 pos, bool scanForward, text_body& tb);
dll_import char* 		 // Does NOT contains a null char, use GetTextLength(text_body&) for the length
										 GetText( // Do not use this to check for presence of text in text_body memory, use GetTextLength(text_body&) instead
															text_body& tb);
dll_import ui32 		 GetTextLength(text_body& tb);
dll_import rectangle // Absolute coords
										 // width will be 0 if it doesn't contain any text
										 // Will have a min height of tb.textHeight
										 GetTextRectangle(text_body& tb);
dll_import ui16      Insert(string_args(string), text_body& tb, ui32 pos); // Returns chars inserted
dll_import bool 		 IsValid(text_body& tb);
dll_import void 		 RemoveChar(text_body& tb, ui32 pos);
dll_import void 		 Render(text_body& tb);

// ******************** Text update ******************** //

const ui8 BulletPointChar = '\b';
const ui8 NewlineChar = 		'\n';

dll_import void  BeginTextUpdate(text_body& text, vector mousePos); // Checks if text is already being updated and calls EndTextUpdate() if not
dll_import void  EndTextUpdate();
dll_import f32 	 GetTextLineHeight(f32 textHeight);
dll_import bool  IsBeingUpdated(text_body& tb);
dll_import bool  TextIsBeingUpdated();

// The following functions are only valid if text is being updated
struct win32_state;
struct text_update_pipeline_data {
	text_body* bodyBeingUpdatedThisFrame; // In case EndTextUpdate() was called this frame within RunTextUpdatePipeline() and want to carry out custom code afterwards. Will be Null otherwise.
	bool 			 wantToLeaveTextBodyUp; 	  // When pressing up at the top edge of a text_body
	bool 			 wantToLeaveTextBodyDown;   // When pressing down at the bottom edge of a text_body
};
dll_import ui16  										 GetCharOffsetFromStart(char* c);
dll_import text_body* 							 GetCurrentTextBody();
dll_import ui16       							 GetCursorCharOffset();
dll_import void  										 InsertCharAtCursor(char c);
dll_import text_update_pipeline_data RunTextUpdatePipeline(win32_state& osState);

// ******************** Cursor ******************** //

dll_import f32    GetCursorAlphaValue();
dll_import vector GetCursorPos(); // Will be relative to the bottom-left of the current text body
dll_import void   MoveCursor(si8 charOffset); // Current offset clamped between 0 and current text_body length
dll_import void   _SetCursorPos(si16 charOffset); // charOffset clamped to current text_body length. Set to -1 to place at the end of the text_body
dll_import void 	_SetCursorPos(f32 x, f32 y); // Coords are absolute, will be clamped to within its boundaries. Set them both to Null to place cursor at the end of the text_body
#define           SetCursorPos _SetCursorPos // Windows already has a SetCursorPos function

// ******************** Rendering ******************** //

dll_import void      DrawRectangleBorder(f32 left, f32 bottom, f32 width, f32 height, 
																				 f32 lineWidth, 
																				 ui8 r, ui8 g, ui8 b);
dll_import void 		 DrawRectangleFull(f32 left, f32 bottom, f32 width, f32 height, 
																			 ui8 r, ui8 g, ui8 b);
dll_import void      DrawCircleBorder(f32 centerX, f32 centerY, f32 radius, 
																			ui8 lineWidth, 
																			ui8 r, ui8 g, ui8 b);
dll_import void 		 DrawCircleFull(f32 centerX, f32 centerY, f32 radius,
																		ui8 r, ui8 g, ui8 b, f32 a);
dll_import void      DrawRectangleFull(f32 left, f32 bottom, f32 width, f32 height, 
																			 ui8 r, ui8 g, ui8 b, f32 a);
dll_import vector    GetTextRenderSize( // Will return a minimum y of height even if no text present, but x will equal 0
									   									 string_args(text), f32 height); 
dll_import rectangle RenderText(string_args(text), 
																f32 x, f32 y, f32 height, 
																bool center);

#endif