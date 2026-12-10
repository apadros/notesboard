#include <windows.h>
#include <gl\gl.h>
#include "apad_array.h"
#include "apad_base_types.h"
#include "apad_error.h"
#include "apad_file.h"
#include "apad_gui.h"
#include "apad_maths.h"
#include "apad_memory.h"
#include "apad_opengl.h"
#include "apad_string.h"
#include "apad_win32_gui.h"
#include "helpers.h"

GUIAppEntryPoint(instance) {
	Win32InitGUI("Bola Pad v0.0", Null, instance);
	
	// Win32 Font API stuff
	#if 0
	{
		// auto file = LoadFile("%windir%\\Fonts\\arial.ttf");
		int ret = AddFontResourceA("arial.ttf");
		Assert(ret == 1);
		// SendMessage(HWND_BROADCAST, WM_FONTCHANGE, NULL, NULL);
		
		HWND windowHandle = Win32GetGUIWindowHandle();
		HDC dc = GetDC(windowHandle);
		BOOL B = TextOutA(dc, 500, 500, "sample text", 11);
		
		// @TODO - Add Gdi32.lib to build.bat before testing any of this
		
		{
			GLYPHMETRICS gm = {};
			MAT2 mt;
			auto mem = AllocateMemory(KiB(1));
			DWORD ret = GetGlyphOutlineA(dc, 'a', GGO_BITMAP, &gm, mem.size, mem.memory, &mt);
			Assert(ret != GDI_ERROR);
			int a= 01;
			Free(mem);
		}
		#if 0
		// Remove manually added font
		{
			auto ret = RemoveFontResourceA("arial.ttf");
			if(ret != 0)
				SendMessage(HWND_BROADCAST, WM_FONTCHANGE, NULL, NULL);
		}
		#endif
	}
	#endif
	
	// @SECTION - Init top menu
	{
		auto* m = GetTopMenu();
		m->background.left = 0;
		m->background.width = Win32GetProgramWindowClientSize().x;
		m->background.height = TopMenuHeight;
		m->background.bottom = Win32GetProgramWindowClientSize().y - m->background.height;
		m->save = AllocateButton(0, m->background.bottom, TopMenuButtonWidth, TopMenuHeight, "Save", Null, TopMenuTextHeight, 0, 0, 0, 1);
		m->load = AllocateButton(TopMenuButtonWidth, m->background.bottom, TopMenuButtonWidth, TopMenuHeight, "Load", Null, TopMenuTextHeight, 0, 0, 0, 1);
	}

	// @SECTION - Init toolbar
	{
		auto* tb = &programState.toolBar;
		tb->background.left = 0;
		tb->background.bottom = 0;
		tb->background.width = ToolbarWidth;
		tb->background.height = GetTopMenu()->background.bottom - TitleBarHeight;

		// Init buttons, starting at the top
		button* buttons[] = { &tb->newNote, &tb->bulletPoint, &tb->noteTitle, &tb->colourPanel, &tb->CreateBoard };
		ForAll(GetArrayLength(buttons)) {
			char* texts[] = { "Note", "Bullet point", "Note title", "Colour Panel", "Folder" } ;
			f32 width = ToobalIconWidth;
			f32 height = ToobalIconWidth;
			f32 textHeight = ToolbarTextHeight;
			*(buttons[it]) = AllocateButton(tb->background.left + tb->background.width / 2 - width / 2, 
																	 tb->background.height - (ToolVerticalSpaceBetweenIcons + height + textHeight * 2) * (it + 1), 
																	 width, height, 
																	 texts[it], Null, textHeight,
																	 ColourPanelButtonsHighlightRGBA);
		}	
	}
	
	// @SECTION - Init starting board
	{
		auto* b = PushType(board, programState.directories);
		Clear(b, sizeof(board));
		
		b->title = AllocateTextBody( // Init as current board title
																 0, GetTopMenu()->background.bottom - TitleBarHeight, Win32GetProgramWindowClientSize().width, (TitleBarHeight - TitleBarTextHeight) / 2, TitleBarTextHeight, Null, TextBodyFlagLetters);
		Insert("Title", Null, b->title, 0);
		
		b->canvas.colour = CreateColourUI8(200, 200, 200);
		b->canvas.scale = 1.0f;
	}
	
	while(true) {
		auto osState = Win32BeginGUIUpdateLoop();
		auto canvas = Win32GetProgramWindowClientSize();
		
		// Run text update pipeline first
		text_update_pipeline_data textUpdatePipelineData = {};
		if(TextIsBeingUpdated() == true)
			textUpdatePipelineData = RunTextUpdatePipeline(osState);
		
		// @SECTION - Colour panel
		// Update colour panel first, nothing else can be interacted with while it is running
		if(GetColourPanel()->display == true) {
			auto* panel = GetColourPanel();
			
			// If we're updating the any of the rgb/hex fields and click anywhere else, end text update
			if(TextIsBeingUpdated() == true && Win32MouseLeftDownThisFrame(osState) == true) {
				text_body* bodies[] = { &panel->red, &panel->green, &panel->blue, &panel->hex };
				ForAll(GetArrayLength(bodies)) {
					if(GetCurrentTextBody() == bodies[it] && MouseOverlapsGUI(osState, bodies[it]->container) == false) {
						EndTextUpdate();
						break;
					}
				}
			}
					
			if(ButtonClicked(panel->ok, osState) == true || ButtonClicked(panel->cancel, osState) == true) { // If OK or Cancel are clicked
				// Store currently selected colour
				if(ButtonClicked(panel->ok, osState) == true) {
					panel->savedMainColour = panel->mainColour;
					panel->savedShade = panel->shade;
				}
				
				if(TextIsBeingUpdated() == true)
					EndTextUpdate();
				
				FreeText(panel->red);
				FreeText(panel->green);
				FreeText(panel->blue);
				FreeText(panel->hex);
				FreeButtonText(panel->ok);
				FreeButtonText(panel->cancel);
				FreeButtonText(panel->save);
				
				panel->display = false;
			}
			else if(ButtonClicked(panel->save, osState) == true) { // Save clicked
				if(panel->favouriteSelected != Null) { // Store in currently selected favourite
					panel->favourites[panel->favouriteSelected - 1].colour = GetCurrentColourPanelColour();
					panel->favourites[panel->favouriteSelected - 1].inited = true;
				}
				else { // Grab next one available
					ForAll(GetArrayLength(panel->favourites)) {
						auto* f = panel->favourites + it;
						if(f->inited == false) {
							f->colour = GetCurrentColourPanelColour();
							f->inited = true;
							break;
						}
					}
				}
			}
			else if( // Increase or decrease RGB fields by 1
							ButtonClicked(panel->redArrowUp, osState) == true || ButtonClicked(panel->redArrowDown, osState) == true ||
						  ButtonClicked(panel->greenArrowUp, osState) == true || ButtonClicked(panel->greenArrowDown, osState) == true ||
						  ButtonClicked(panel->blueArrowUp, osState) == true || ButtonClicked(panel->blueArrowDown, osState) == true) 
			{
				button* buttons[] = { &panel->redArrowUp, &panel->redArrowDown, &panel->greenArrowUp, &panel->greenArrowDown, &panel->blueArrowUp, &panel->blueArrowDown };
				ForAll(GetArrayLength(buttons)) {
					auto* b = buttons[it];
					if(ButtonClicked(*b, osState) == true) {
						// Get the right text field string
						char* text = Null;
						if(it <= 1)
							text = GetText(panel->red);
						else if(it <= 3)
							text = GetText(panel->green);
						else
							text = GetText(panel->blue);
						
						ui32 i = StringToInt(text, Null);
						if(it % 2 == 0 && i < 255)
							i += 1;
						else if(it % 2 == 1 && i > 0)
							i -= 1;
							
						// Pad the string with zeroes
						if(i <= 9)
							text = Concatenate(2, "00", ToString(i));
						else if(i <= 99)
							text = Concatenate(2, "0", ToString(i));
						else
							text = ToString(i);
						
						// Update text field
						text_body* body = Null;
						if(it <= 1)
							body = &panel->red;
						else if(it <= 3)
							body = &panel->green;
						else
							body = &panel->blue;
						ClearText(*body);
						Insert(text, 3, *body, 0);
						
						// Free memory
						Free(text);
				
						// Update rest of the colour panel
						SetColourPanelColour(StringToInt(GetText(panel->red), Null), StringToInt(GetText(panel->green), Null), StringToInt(GetText(panel->blue), Null));
						SetColourPanelHexText();
						
						break;
					}
				}
			}
			else if(osState.mouseLeftDoubleClick == true && MouseOverlapsGUI(osState, panel->red.container) == true) // Interact with red field
				BeginTextUpdate(panel->red, NullVector);
			else if(osState.mouseLeftDoubleClick == true && MouseOverlapsGUI(osState, panel->green.container) == true) // Interact with green field
				BeginTextUpdate(panel->green, NullVector);
			else if(osState.mouseLeftDoubleClick == true && MouseOverlapsGUI(osState, panel->blue.container) == true) // Interact with blue field
				BeginTextUpdate(panel->blue, NullVector);
			else if(osState.mouseLeftDoubleClick == true && MouseOverlapsGUI(osState, panel->hex.container) == true) // Interact with hex field
				BeginTextUpdate(panel->hex, NullVector);
			else if( // Begin outer colour wheel update
							Win32MouseLeftDownThisFrame(osState) == true && 
							Overlap(UnpackVector(GetCenter(GetColourPanelWheelRectangle())), UnpackVector(osState.mousePos), GetColourPanelWheelRectangle().height / 2) == true && 
							Overlap(UnpackVector(GetCenter(GetColourPanelWheelRectangle())), UnpackVector(osState.mousePos), GetColourPanelWheelRectangle().height / 2 - ColourWheelThickness) == false) 
			{
				panel->updatingMainColour = true;
				if(TextIsBeingUpdated() == true && GetCurrentTextBody() == &panel->hex)
					EndTextUpdate();
			}
			else if(panel->updatingMainColour == true) { // Update current colour
				if(osState.mouseLeftDown == true) {
					// Angle of current selection
					f32 angle = 0; // About the horizontal axis
					vector vec = osState.mousePos - GetCenter(GetColourPanelWheelRectangle());
					if(vec.x == 0)
						angle = vec.y > 0 ? 90 : 270;
					else if(vec.y == 0)
						angle = vec.x > 0 ? 0 : 180;
					else {
						f32 a = Magnitude(vec.x);
						f32 o = Magnitude(vec.y);
						angle = ArcTan(o / a);
						if(vec.x < 0 && vec.y > 0)
							angle = 180 - angle;
						else if(vec.x < 0 && vec.y < 0)
							angle += 180;
						else if(vec.x > 0 && vec.y < 0)
							angle = 360 - angle;
					}
					
					// Adjust angle to start from the vertical axis (red)
					angle -= 90;
					if(angle < 0)
						angle += 360;
					
					panel->mainColour = angle;
					
					SetColourPanelRGBHexText();
				}
				else
					panel->updatingMainColour = false;
			}
			else if( // Begin inner colour rectangle update
							Win32MouseLeftDownThisFrame(osState) == true && 
							Overlap(UnpackVector(osState.mousePos), UnpackRectangle(GetColourPanelRectangleRectangle())) == true)
				panel->updatingShade = true;
			else if(panel->updatingShade == true) { // Update shade rectangle
				if(osState.mouseLeftDown == true) {
					auto rec = GetColourPanelRectangleRectangle();
					vector vec = osState.mousePos - rec.pos;
					Clamp(vec.x, 0, rec.width);
					Clamp(vec.y, 0, rec.height);
					vec.x /= rec.width;
					vec.y /= rec.height;
					panel->shade = vec;
					SetColourPanelRGBHexText();
				}
				else
					panel->updatingShade = false;
			}
			else if(Win32MouseLeftDownThisFrame(osState) == true) { // Check for selection of favourite colours
				ForAll(GetArrayLength(panel->favourites)) {
					auto* f = panel->favourites + it;
					if(Overlap(UnpackVector(osState.mousePos), UnpackVector(f->center), f->radius) == true) {
						panel->favouriteSelected = it + 1;
						if(f->inited == true) {
							SetColourPanelColour(UnpackColourUI8(f->colour));
							SetColourPanelRGBHexText();
						}
						
						break;
					}
				}
			}
			else if( // Update current colour based on updates to RGB & hex text bodies
							IsBeingUpdated(panel->red) == true || IsBeingUpdated(panel->green) == true || IsBeingUpdated(panel->blue) == true || IsBeingUpdated(panel->hex) == true || 
							textUpdatePipelineData.bodyBeingUpdatedThisFrame == &panel->red || textUpdatePipelineData.bodyBeingUpdatedThisFrame == &panel->green ||
							textUpdatePipelineData.bodyBeingUpdatedThisFrame == &panel->blue || textUpdatePipelineData.bodyBeingUpdatedThisFrame == &panel->hex) 
			{ 
				if( // EndTextUpdate() was called within RunTextUpdatePipeline(). If ESC was pressed, return to what was there before
						textUpdatePipelineData.bodyBeingUpdatedThisFrame != Null && osState.escapePressed == true) 
				{
					panel->mainColour = panel->savedMainColour;
					panel->shade = panel->savedShade;
					SetColourPanelRGBHexText();
				}
				else if(IsBeingUpdated(panel->hex) == true && (osState.keyPressed != Null || osState.enterPressed == true)) { // Special case for hex field
					if((osState.keyPressed >= 'a' && osState.keyPressed <= 'f' || osState.keyPressed <= 'A' && osState.keyPressed >= 'F' || osState.keyPressed >= '0' && osState.keyPressed <= '9') == false) // Chars must be hex
						RemoveChar(panel->hex, GetCursorCharOffset() - 1);
				
					char* text = GetText(panel->hex);
					if(GetLength(text) == 7 && text[0] == '#') { // Update only with full #xxxxxx format
						ui32 b = ConvertHexToUI32(text + 4, Null);
						ui32 g = ConvertHexToUI32(text + 2, 2);
						ui32 r = ConvertHexToUI32(text, 2);
						
						SetColourPanelColour(r, g, b);
						SetColourPanelRGBText(r, panel->red);
						SetColourPanelRGBText(g, panel->green);
						SetColourPanelRGBText(b, panel->blue);
					}
				}
				else if(osState.keyPressed != Null || osState.backspacePressed == true || osState.enterPressed == true) { // Change of value
					// Check for new value and clamp between 0 and 255
					if(IsBeingUpdated(panel->red) == true || IsBeingUpdated(panel->green) == true || IsBeingUpdated(panel->blue) == true) {
						text_body* b = Null;
						if(IsBeingUpdated(panel->red) == true)
							b = &panel->red;
						else if(IsBeingUpdated(panel->green) == true)
							b = &panel->green;
						else
							b = &panel->blue;
						
						char* text = GetText(*b);
						ui32  i = StringToInt(text, Null);
						if(i > 255) {
							ClearText(*b);
							Insert("255", 3, *b, 0);
						}
						
						SetColourPanelColour(StringToInt(GetText(panel->red), Null), StringToInt(GetText(panel->green), Null), StringToInt(GetText(panel->blue), Null));
						SetColourPanelHexText();
					}	
				}
			}
			
			goto label_rendering; // Need this since it will partially overlap the canvas
		}
		
		// @SECTION - Top menu
		if(MouseOverlapsGUI(osState, GetTopMenu()->background) == true) {
			auto* m = GetTopMenu();
			if(ButtonClicked(m->save, osState) == true) {
				// Set correct directory
				char* current = Win32GetCurrentDirectory();
				if(AreEqual(current, Null, "Boards", Null) == false) {
					if(Win32DirectoryExists("Boards", Null) == false)
						Win32CreateDirectory("Boards", Null);
					Win32SetCurrentDirectory("Boards", Null);
				}
				Free(current);

				char* path = SaveFileAsGUI(Null, Null, "Bola boards\0*.bb\0\0", Null); // Get save file path
				if(path != Null) {
					// @WIP
					auto memory = AllocateStack();
					
					// @TODO - For each board, loop and store all notes, loop and store all boards
					
					// Start with base board
					{
						auto* current = (board*)GetMemory(programState.directories);
						PushInstance(current->pos, memory);
						
						char* text = GetTitleText(current);
						if(text != Null) {
							Push(text, Null, true, memory);
							Free(text);
						}
						
						// Store notes
						BeginNotesMemoryLoop(current->notes, allocated, n) {
							if(*allocated == true) {
								// @WIP - We need a way to indicate if note has stored a title
								if(NoteHasTitle(n) == true && GetTextLength(n->title) > 0) { // Store title
									char* text = GetText(n->title);
									auto  length = GetTextLength(n->title);
									// @WIP - Store
								}
								
								// @WIP - We need a way to indicate if note has stored text
								if(GetTextLength(n->text) > 0) {
									char* text = GetText(n->text);
									auto  length = GetTextLength(n->text);
									
								}
							}
						}
						EndNotesMemoryLoop();
						
						// @WIP - Store boards
						BeginBoardsMemoryLoop(current->boards, allocated, b) {
							
						}
						EndBoardsMemoryLoop();
					}
					
					// Store custom colours
					{
						auto* panel = GetColourPanel();
						
						ForAll(GetArrayLength(panel->favourites)) {
							auto* f = panel->favourites + it;
							PushInstance(f->inited, memory);
							if(f->inited == true) {
								PushInstance(f->colour.red.i, memory);
								PushInstance(f->colour.green.i, memory);
								PushInstance(f->colour.blue.i, memory);
							}
						}
					}
					
					// Notes
					{
						auto* current = GetCurrentBoard();
						BeginNotesMemoryLoop(current->notes, allocated, n) {
							if(*allocated == true) {
								// Store the pos
								f32* f = PushType(f32, memory);
								*f = n->text.container.pos.x;
								f = PushType(f32, memory);
								*f = n->text.container.pos.y;
	
								// Text contents
								if(NoteHasTitle(n) == true)
									Push(GetText(n->title), false, memory);
								Push(Null, true, memory);
	
								if(GetTextLength(n->text) > 0)
									Push(GetText(n->text), false, memory);
								Push(Null, true, memory);
							}
						}
						EndNotesMemoryLoop();
					}
					
					SaveFile(GetMemory(memory), memory.size, path, Null);
					Win32DisplayInfoBox("File saved!", Null, false);

					Free(memory);
				}
			}
			else if(ButtonClicked(m->load, osState) == true) {
				// Set correct directory
				auto* current = Win32GetCurrentDirectory();
				if(AreEqual(current, Null, "Boards", Null) == false) {
					if(Win32DirectoryExists("Boards", Null) == false) {
						Win32DisplayInfoBox("No files to load yet", Null, false);
						Free(current);
						goto label_rendering; // Nothing to open if the directory didn't even exist
					}
					Win32SetCurrentDirectory("Boards", Null);
				}
				Free(current);

				char* path = OpenFileGUI(".\\Boards", Null, "Bola boards\0*.bb\0\0", Null); // Get open file path
				if(path != Null && FileExists(path, Null) == true) {
					#if 0
					auto file = LoadFile(path, Null);
					void* data = GetMemory(file);

					// Extract board title
					char* boardTitle = (char*)data;
					MovePtr(data, GetLength(boardTitle) + 1);
					if(boardTitle[0] != '\0')
						UpdateTitleText(boardTitle, Null);
					
					// Extract custom colours
					{
						auto* panel = GetColourPanel();
						
						ForAll(GetArrayLength(panel->favourites)) {
							auto* f = panel->favourites + it;
							f->inited = false;
							ClearInstance(f->colour);
							
							f->inited = ReadMemMovePtr(data, bool);
							if(f->inited == true) {
								ui8 red = ReadMemMovePtr(data, ui8);
								ui8 green = ReadMemMovePtr(data, ui8);
								ui8 blue = ReadMemMovePtr(data, ui8);
								f->colour = CreateColourUI8(red, green, blue);
							}
						}
					}
					
					// Extract notes
					Clear(programState.notes.memory);
					while(data < (ui8*)GetMemory(file) + GetSize(file)) {
						f32 x = ReadMemMovePtr(data, f32);
						f32 y = ReadMemMovePtr(data, f32);

						char* title = (char*)data;
						MovePtr(data, GetLength(title) + 1);

						char* text = (char*)data;
						MovePtr(data, GetLength(text) + 1);

						auto* n = CreateNote(CreateVector(x, y), title[0] == '\0' ? Null : title, text[0] == '\0' ? Null : text);
					}
					#endif
				}
			}
			
			goto label_rendering;
		}

		// @SECTION - Title bar
		if(MouseOverlapsGUI(osState, GetTitleRectangle()) == true && IsValid(programState.backButton) == true && ButtonClicked(programState.backButton, osState) == true) // Back button clicked
			CloseCurrentBoard();
		else if(osState.mouseLeftDoubleClick == true && MouseOverlapsGUI(osState, GetTitleRectangle()) == true) { // Change title text
			auto& tb = GetTitleTextBody(GetCurrentBoard());
			BeginTextUpdate(tb, osState.mousePos);
			goto label_rendering;
		}
		else if( // Clicking out of the title bar while updating it
						TitleIsBeingUpdated() == true && Win32MouseLeftDownThisFrame(osState) == true && MouseOverlapsGUI(osState, GetTitleRectangle()) == false)
			EndTextUpdate();
		
		// @SECTION - Toolbar
		if(ButtonClicked(GetToolBar()->newNote, osState) == true) { // Create new note
			auto pos = ConvertToCanvasSpace(0, osState.mousePos.y - NoteMinHeight / 2);
			auto* n = CreateNote(pos, Null, Null);
			SetCurrentNote(n);
			programState.state = program_state::NoteCreated;
			goto label_rendering;
		}
		else if(NoteTextIsBeingUpdated() == true && ButtonClicked(GetToolBar()->bulletPoint, osState) == true) // Add a bullet point
			InsertCharAtCursor(BulletPointChar); // Will check viability first
		else if(GetCurrentNote() != Null && ButtonClicked(GetToolBar()->noteTitle, osState) == true) { // Add a title to the currently selected note
			auto* n = GetCurrentNote();
			if(NoteHasTitle(n) == false) {
				auto textRec = GetTextRectangle(n->text);
				n->title = AllocateTextBody(textRec.left, GetTopRight(textRec).y, NoteMinWidth, NoteTextBorderOffset, NoteTitleTextHeight, Null, TextBodyFlagLetters);
				Insert("Title", Null, n->title, 0);
				UpdateNoteContainers(n);
			}
		}
		else if(GetColourPanel()->display == false && ButtonClicked(GetToolBar()->colourPanel, osState) == true) // Open colour panel
			OpenColourPanel();
		else if(ButtonClicked(GetToolBar()->CreateBoard, osState) == true) { // Create new board
			auto pos = ConvertToCanvasSpace(0, osState.mousePos.y - NoteMinHeight / 2);
			auto* f = CreateBoard(pos, Null);
			programState.currentSelection = GetOffset(f, GetCurrentBoard()->boards.memory);
			programState.state = program_state::BoardCreated;
			goto label_rendering;
		}

		// @SECTION - Notes
		if(osState.mouseLeftDoubleClick == true) { // Begin writing regardless of whether a note is selected @TODO - Technically a note would have already been selected be 1st mouse click, simplify?
			auto* previouslySelected = GetCurrentNote();
			SetCurrentNote(Null);

			// Set current note
			auto* current = GetCurrentBoard();
			BeginNotesMemoryLoop(current->notes, allocated, n) {
				if(*allocated == true && MouseOverlapsCanvas(osState, GetNoteOverallRectangle(n)) == true) {
					SetCurrentNote(n);
					break;
				}
			}
			EndNotesMemoryLoop();

			// Decide whether to update the title of the text body
			if(GetCurrentNote() != Null) {
				auto* n = GetCurrentNote();

				auto mousePosCanvas = ConvertToCanvasSpace(osState.mousePos);
				if(NoteHasTitle(n) == true && MouseOverlapsCanvas(osState, n->title.container) == true) { // Update title
					BeginTextUpdate(GetCurrentNote()->title, mousePosCanvas);
					goto label_rendering;
				}
				else if(MouseOverlapsCanvas(osState, n->text.container) == true) { // Update text
					auto* n = GetCurrentNote();
					BeginTextUpdate(n->text, mousePosCanvas);					
					goto label_rendering;
				}
			}
		}
		else if(Win32MouseLeftDownThisFrame(osState) == true && NoteIsBeingUpdated() == false) { // Select only when not updating text
			auto* previouslySelected = GetCurrentNote();
			SetCurrentNote(Null);
			
			auto mousePosCanvas = ConvertToCanvasSpace(osState.mousePos.x, osState.mousePos.y);
			auto* current = GetCurrentBoard();
			BeginNotesMemoryLoop(current->notes, allocated, n) {
				if(*allocated == true && MouseOverlapsCanvas(osState, GetNoteOverallRectangle(n)) == true) {
					SetCurrentNote(n);
					programState.state = program_state::NoteMoving;
					break;
				}
			}
			EndNotesMemoryLoop();

			// If we selected a different note or text was being written elsewhere, end writing
			if(TextIsBeingUpdated() == true && (GetCurrentNote() == Null || previouslySelected != GetCurrentNote()))
				EndTextUpdate();
		}
		else if((programState.state == program_state::NoteCreated || programState.state == program_state::NoteMoving) && osState.mouseLeftDown == true) { // Move
			auto* n = GetCurrentNote();
			Assert(n != Null);

			// Mouse moves in viewport space
			vector newPosCanvas = n->text.container.pos + ConvertToCanvasSpace(osState.mouseTranslation);

			// When moving a new note outside of the toolbar, ensure it can't be moved back in
			if(programState.state == program_state::NoteCreated) {
				f32 toolbarEdgeCanvas = ConvertToCanvasSpace(programState.toolBar.background.left + programState.toolBar.background.width, Null).x;
				if(newPosCanvas.x >= toolbarEdgeCanvas)
					programState.state = program_state::NoteMoving;
			}

			// Move
			n->text.container.pos = newPosCanvas;
			if(NoteHasTitle(n) == true) {
				n->title.container.left = n->text.container.left;
				n->title.container.bottom = GetTopRight(n->text.container).y;
			}
		}
		else if((programState.state == program_state::NoteCreated || programState.state == program_state::NoteMoving) && osState.mouseLeftDown == false) { // Drop
			auto* n = GetCurrentNote();
			Assert(n != Null);
			
			programState.state = program_state::NoteSelected;
			
			// If the note was just created, drop it outside of the toolbar
			Assert(GetCurrentNote() != Null);
			f32 toolbarEdgeCanvas = ConvertToCanvasSpace(programState.toolBar.background.left + programState.toolBar.background.width, Null).x;
			if(n->text.container.pos.x < toolbarEdgeCanvas && programState.state == program_state::NoteCreated)
				n->text.container.pos.x = toolbarEdgeCanvas;

			// Check if dropped into another board
			auto* f = MouseOverlapsBoard(osState);
			if(f != Null) {
				// Temporarily switch to target board and create new note, then delete old one
				OpenBoard(f);
				CreateNote( // Create on target board memory
									  NullVector, 
									  NoteHasTitle(n) == true ? GetText(n->title) : Null, 
									  GetTextLength(n->text) > 0 ? GetText(n->text) : Null);
				CloseCurrentBoard();
				DeleteNote(n);
				SetCurrentNote(Null);
			}
		}
		else if(GetCurrentNote() != Null && TextIsBeingUpdated() == false && (osState.deletePressed == true || osState.backspacePressed == true)) { // Delete note
			FreeText(GetCurrentNote()->text);
			if(IsValid(GetCurrentNote()->title) == true)
				FreeText(GetCurrentNote()->title);
			SetCurrentNote(Null);
		}
		else if(NoteTitleIsBeingUpdated() == true && textUpdatePipelineData.wantToLeaveTextBodyDown == true) { // If we're updating a note title and want to move down, go to the text section
			auto* n = GetCurrentNote();

			f32 cursorXAbs = GetTextRectangle(n->title).left + GetCursorPos().x;

			BeginTextUpdate(n->text, NullVector);

			auto textRec = GetTextRectangle(n->text);
			f32 xRel = cursorXAbs - textRec.left;
			f32 yRel = textRec.height - n->text.textHeight;
			SetCursorPos(xRel, yRel);
		}
		else if(NoteTextIsBeingUpdated() == true && textUpdatePipelineData.wantToLeaveTextBodyUp == true && NoteHasTitle(GetCurrentNote()) == true) { // If we're updating a note title and want to move down, go to the text section
			auto* n = GetCurrentNote();

			f32 cursorXAbs = GetTextRectangle(n->text).left + GetCursorPos().x;

			BeginTextUpdate(n->title, NullVector);

			f32 xRel = cursorXAbs - GetTextRectangle(n->title).left;
			f32 yRel = GetTextRectangle(n->text).height;
			SetCursorPos(xRel, yRel);
		}
		else if(GetCurrentNote() != Null && Win32MouseLeftDownThisFrame(osState) == true && MouseOverlapsCanvas(osState, GetNoteOverallRectangle(GetCurrentNote())) == false) { // Clicking out of the currently selected note
			if(NoteIsBeingUpdated() == true)
				EndTextUpdate();
			SetCurrentNote(Null);
		}
		if(NoteTextIsBeingUpdated() == true || NoteTitleIsBeingUpdated() == true)
			UpdateNoteContainers(GetCurrentNote());
		
		// @SECTION - Boards
		if(osState.mouseLeftDoubleClick == true && MouseOverlapsBoard(osState) != Null) { // Open or rename board
			auto* b = MouseOverlapsBoard(osState);
			if(Overlap(UnpackVector(osState.mousePos), UnpackRectangle(GetTextRectangle(b->title))) == true) // Rename
				BeginTextUpdate(b->title, osState.mousePos);
			else // Open
				OpenBoard(b);
		}
		else if(Win32MouseLeftDownThisFrame(osState) == true && MouseIsWithinCanvasSpace(osState) == true) { // Check for selection
			vector mousePos = ConvertToCanvasSpace(osState.mousePos);
			auto* current = GetCurrentBoard();
			BeginBoardsMemoryLoop(current->boards, allocated, b) {
				if(*allocated == true) {
					Assert(IsValid(b->title) == true);
					if(Overlap(UnpackVector(mousePos), UnpackVector(b->pos), BoardIconSize, BoardIconSize) == true) { // Select board itself
						if(TextIsBeingUpdated() == true)
							EndTextUpdate();
						programState.currentSelection = GetOffset(b, GetCurrentBoard()->boards.memory);
						programState.state = program_state::BoardMoving;
						BreakBoardsMemoryLoop();
					}
				}
			}
			EndBoardsMemoryLoop()
		}
		else if(programState.state == program_state::BoardSelected && textUpdatePipelineData.bodyBeingUpdatedThisFrame == &(((board*)GetMemory(programState.currentSelection))->title) == true) { // If EndTextUpdate() is called while editing a board's text
			auto* b = (board*)GetMemory(programState.currentSelection);
			if(GetTextLength(b->title) == 0)
				Insert("Folder", 6, b->title, 0);
		}
		else if(programState.state == program_state::BoardCreated || programState.state == program_state::BoardMoving) { // Moving
			auto* b = (board*)GetMemory(programState.currentSelection);
			Assert(b != Null);
			
			if(osState.mouseLeftDown == true) { // Moving
				// When moving a new board outside of the toolbar, ensure it can't be moved back in
				vector newPosCanvas = b->pos + ConvertToCanvasSpace(osState.mouseTranslation);
				
				if(programState.state == program_state::BoardCreated) {
					f32 toolbarEdgeCanvas = ConvertToCanvasSpace(programState.toolBar.background.left + programState.toolBar.background.width, Null).x;
					if(newPosCanvas.x >= toolbarEdgeCanvas)
						programState.state = program_state::BoardMoving;
				}
				
				vector delta = newPosCanvas - b->pos;
				b->pos += delta;
				b->title.container.pos += delta;
			}
			else { // Drop
				programState.state = program_state::BoardSelected;
	
				// If the board was just created, drop it outside of the toolbar
				f32 toolbarEdgeCanvas = ConvertToCanvasSpace(programState.toolBar.background.left + programState.toolBar.background.width, Null).x;
				if(b->pos.x < toolbarEdgeCanvas && programState.state == program_state::BoardCreated) {
					b->pos.x = toolbarEdgeCanvas;
					b->title.container.left = toolbarEdgeCanvas;
				}
	
				programState.state = program_state::BoardSelected;
			}
		}
		
		// @SECTION - Update scaling
		if(osState.mouseWheelRotation != 0.0f) {
			auto* b = GetCurrentBoard();
			auto  mousePosPre = ConvertToCanvasSpace(osState.mousePos);
			b->canvas.scale += osState.mouseWheelRotation / 10;
			if(b->canvas.scale <= 0.0f)
				b->canvas.scale = 0.1f;
			auto   mousePosPost = ConvertToCanvasSpace(osState.mousePos);
			vector mouseTranslationCanvas = mousePosPost - mousePosPre;
			b->canvas.translation += mouseTranslationCanvas * b->canvas.scale;
		}

		// @SECTION - Update translations
		if(osState.mouseRightDown == true && (osState.mouseTranslation.x != 0 || osState.mouseTranslation.y != 0)) {
			auto* b = GetCurrentBoard();
			b->canvas.translation.x += osState.mouseTranslation.x;
			b->canvas.translation.y += osState.mouseTranslation.y;
		}

		// Use gotos to keep things tidy instead of if else everywhere
		label_rendering:
		
		// Render canvas background
		SetGUIProjectionMatrix();
		DrawRectangleFull(0, 0, Win32GetProgramWindowClientSize().width, Win32GetProgramWindowClientSize().height, UnpackColourUI8(GetCurrentBoard()->canvas.colour), 1);
		
		SetCanvasProjetionMatrix();
		
		// @SECTION - Render boards
		{
			auto* current = GetCurrentBoard();
			BeginBoardsMemoryLoop(current->boards, allocated, b) {
				if(*allocated == true) {
					if(programState.state == program_state::NoteMoving && Overlap(UnpackVector(osState.mousePos), UnpackVector(b->pos), BoardIconSize, BoardIconSize) == true) // If moving a note and overlaps with board
						DrawRectangleFull(UnpackVector(b->pos), BoardIconSize, BoardIconSize, 255, 0, 0); // Render red
					else
						DrawRectangleFull(UnpackVector(b->pos), BoardIconSize, BoardIconSize, 0, 255, 0); // Render green
					Assert(IsValid(b->title) == true);
					Render(b->title);
				}
			}
			EndBoardsMemoryLoop();
		}

		// @SECTION - Render notes
		{
			auto* current = GetCurrentBoard();
			BeginNotesMemoryLoop(current->notes, allocated, n) {
				if(*allocated == true) {
					bool draw = true;
					if(GetCurrentNote() == n && programState.state == program_state::NoteCreated) // Recently created notes will be drawn in front of the UI, further down
						draw = false;
	
					if(draw == true) {
						DrawRectangleFull(UnpackRectangle(GetNoteOverallRectangle(n)), 255, 255, 255, 1);
						DrawRectangleBorder(UnpackRectangle(GetNoteOverallRectangle(n)), UIBorderThickness, 230, 230, 230);
					}
				}
			}
			EndNotesMemoryLoop();
		}
		if(GetCurrentNote() != Null && programState.state == program_state::NoteCreated) // Draw border on a selected note
			DrawRectangleBorder(UnpackRectangle(GetNoteOverallRectangle(GetCurrentNote())), UIBorderThickness, 0, 0, 0);

		// @TODO - Is Win32GetMousePoswidthinClient() needed anymore?

		// Render notes text and title if it has one, then update note background rectangle
		{
			auto* current = GetCurrentBoard();
			BeginNotesMemoryLoop(current->notes, allocated, n) {
				if(*allocated == true) {
					if(GetTextLength(n->text) > 0)
						Render(n->text);
					if(NoteHasTitle(n) == true && GetTextLength(n->title) > 0)
						Render(n->title);
				}
			}
			EndNotesMemoryLoop();
		}
		
		// Draw the overlying UI
		SetGUIProjectionMatrix();

		// @SECTION - Render the toolbar
		{
			auto* tb = &programState.toolBar;
			DrawRectangleFull(UnpackRectangle(programState.toolBar.background), 255, 255, 255, 1); // Background
			
			button* buttons[] = { &tb->newNote, &tb->bulletPoint, &tb->noteTitle, &tb->colourPanel, &tb->CreateBoard };
			ForAll(GetArrayLength(buttons)) { // Buttons
				auto* b = buttons[it];
				Render(*b, UIBorderThickness, osState.mousePos, false);
				f32 bottom = b->rectangle.bottom - b->textHeight * 2;
				RenderText(b->text, GetLength(b->text), GetCenter(b->rectangle).x, bottom, b->textHeight, true);
			}
			
			// Draw separator
			glLineWidth(UIBorderThickness);
			glColor3f(0, 0, 0);
			glBegin(GL_LINES);
			glVertex2s(tb->background.width, 0);
			glVertex2s(tb->background.width, tb->background.height);
			glEnd();
			AssertOpenGL();
		}

		// @SECTION - Render the title bar
		{
			auto& tb = GetTitleTextBody(GetCurrentBoard());
			DrawRectangleFull(UnpackRectangle(tb.container), 255, 255, 255, 1);
			if(GetTextLength(tb) > 1)
				Render(tb);
			
			// Back button
			if(IsValid(programState.backButton) == true)
				Render(programState.backButton, UIBorderThickness, osState.mousePos, true);

			// Draw separator
			glLineWidth(UIBorderThickness);
			glColor3f(0, 0, 0);
			glBegin(GL_LINES);
			glVertex2s(tb.container.left, tb.container.bottom);
			glVertex2s(tb.container.left + tb.container.width, tb.container.bottom);
			glEnd();
			AssertOpenGL();
		}

		// If a note was just created, draw in front of the tool bar
		if(GetCurrentNote() != Null && programState.state == program_state::NoteCreated) {
			SetCanvasProjetionMatrix();
			auto rec = GetNoteOverallRectangle(GetCurrentNote());
			DrawRectangleFull(UnpackRectangle(rec), 255, 255, 255, 1);
			DrawRectangleBorder(UnpackRectangle(rec), UIBorderThickness, 0, 0, 0);
		}
		
		// If a board was just created, draw in front of the tool bar
		if(GetMemory(programState.currentSelection) != Null && programState.state == program_state::BoardCreated) {
			SetCanvasProjetionMatrix();
			auto* f = (board*)GetMemory(programState.currentSelection);
			DrawRectangleFull(UnpackVector(f->pos), BoardIconSize, BoardIconSize, 0, 255, 0);
		}

		// @SECTION - Render top menu
		{
			SetGUIProjectionMatrix();

			auto* m = GetTopMenu();
			DrawRectangleFull(UnpackRectangle(m->background), 146, 139, 183, 1);

			// Render text
			Render(m->save, Null, osState.mousePos, true);
			Render(m->load, Null, osState.mousePos, true);

			// Draw separators
			glColor3f(1, 1, 1);
			glLineWidth(UIBorderThickness);
			glBegin(GL_LINES);
			glVertex2f(GetTopRight(m->save.rectangle).x, m->save.rectangle.bottom + m->save.rectangle.height / 4);
			glVertex2f(GetTopRight(m->save.rectangle).x, m->save.rectangle.bottom + m->save.rectangle.height * 3 / 4);
			glColor3f(0, 0, 0);
			glVertex2f(m->background.left, m->background.bottom);
			glVertex2f(GetTopRight(m->background).width, m->background.bottom);
			glEnd();
			AssertOpenGL();
		}

		// @SECTION - Render colour panel
		if(GetColourPanel()->display == true) {
			auto* panel = GetColourPanel();

			SetGUIProjectionMatrix();
			DrawRectangleFull(UnpackRectangle(panel->frame), 255, 255, 255, 1); // Draw the frame
			DrawRectangleBorder(UnpackRectangle(panel->frame), UIBorderThickness, 0, 0, 0);

			// Draw outer colour wheel and current colour selection
			{
				rectangle wheel = GetColourPanelWheelRectangle();
				f32* outer = GenerateCircularCoords(ColourWheelVertices, UnpackVector(GetCenter(wheel)), wheel.height / 2);
				f32* inner = GenerateCircularCoords(ColourWheelVertices, UnpackVector(GetCenter(wheel)), wheel.height / 2 - ColourWheelThickness);
				
				glBegin(GL_TRIANGLE_STRIP);
				ForAll(ColourWheelVertices) {
					f32 angle = it * 360 / ColourWheelVertices;
					
					colour c = GetColourPanelWheelColour(angle);
					glColor3f(UnpackColourF32(c));
					
					glVertex2f(inner[it * 2], inner[it * 2 + 1]);
					glVertex2f(outer[it * 2], outer[it * 2 + 1]);					
				}
				glColor3f(1.0f, 0, 0);
				glVertex2f(inner[0], inner[1]);
				glVertex2f(outer[0], outer[1]);
				glEnd();
				
				Win32FreeMemory(outer);
				Win32FreeMemory(inner);

				// Draw edges
				DrawCircleBorder(UnpackVector(GetCenter(wheel)), wheel.width / 2, UIBorderThickness, 0, 0, 0);
				DrawCircleBorder(UnpackVector(GetCenter(wheel)), wheel.width / 2 - ColourWheelThickness, UIBorderThickness, 0, 0, 0);
				
				// Draw current colour selection
				{
					vector pos = GetCenter(wheel) + CreateVector(-Sine(panel->mainColour), Cos(panel->mainColour)) * (wheel.height / 2 - ColourWheelThickness / 2);
					f32 radius = ColourWheelThickness / 2;
					DrawCircleFull(UnpackVector(pos), radius, 255, 255, 255, 1.0f);
					DrawCircleBorder(UnpackVector(pos), radius, UIBorderThickness, 0, 0, 0);
				}

				AssertOpenGL();
			}
			
			// Determine outer wheel colour
			colour outerWheelColour = GetColourPanelWheelColour(panel->mainColour);

			// Draw inner colour rectangle and current colour selection
			{
				rectangle rec = GetColourPanelRectangleRectangle();
				
				glBegin(GL_QUADS);
				glColor3f(0, 0, 0);
				glVertex2f(rec.left, rec.bottom);
				glColor3f(1.0f, 1.0f, 1.0f);
				glVertex2f(rec.left + rec.width, rec.bottom);
				glColor3f(UnpackColourF32(outerWheelColour));
				glVertex2f(rec.left + rec.width, rec.bottom + rec.height);
				glColor3f(UnpackColourF32(outerWheelColour));
				glVertex2f(rec.left, rec.bottom + rec.height);
				glEnd();
				
				DrawRectangleBorder(UnpackRectangle(rec), UIBorderThickness, 0, 0, 0);
				
				// Draw current colour selection
				{
					vector pos = CreateVector(rec.left + panel->shade.x * rec.width, rec.bottom + panel->shade.y * rec.height);
					f32 radius = ColourWheelThickness / 2;
					DrawCircleFull(UnpackVector(pos), radius, 255, 255, 255, 1.0f);
					DrawCircleBorder(UnpackVector(pos), radius, UIBorderThickness, 0, 0, 0);
				}

				AssertOpenGL();
			}
			
			// Draw final colour
			{
				// Final colour taking the shade into consideration
				auto colour = GetCurrentColourPanelColour();
				
				// Render
				auto wheel = GetColourPanelWheelRectangle();
				f32  radius = ColourPanelFavouritesLayerHeight / 4;
				f32* vertices = GenerateCircularCoords(ColourWheelVertices, UnpackVector(GetCenter(wheel)), radius);
				DrawCircleBorder(wheel.left + radius, wheel.bottom - radius, radius, UIBorderThickness, 0, 0, 0);
				DrawCircleFull(wheel.left + radius, wheel.bottom - radius, radius, UnpackColourUI8(colour), 1.0f);
				Win32FreeMemory(vertices);
			}
			
			// RGB & hex panels & buttons
			{
				// Red
				DrawRectangleBorder(UnpackRectangle(panel->red.container), UIBorderThickness, 0, 0, 0);
				Render(panel->red);
				RenderText("Red", Null, GetTopRight(panel->redArrowUp.rectangle).x + ColourPanelEdgeOffset, GetTextRectangle(panel->red).bottom, panel->red.textHeight, false);
				Render(panel->redArrowUp, UIBorderThickness, osState.mousePos, false);
				Render(panel->redArrowDown, UIBorderThickness, osState.mousePos, false);

				// Green
				DrawRectangleBorder(UnpackRectangle(panel->green.container), UIBorderThickness, 0, 0, 0);
				Render(panel->green);
				RenderText("Green", Null, GetTopRight(panel->greenArrowUp.rectangle).x + ColourPanelEdgeOffset, GetTextRectangle(panel->green).bottom, panel->green.textHeight, false);
				Render(panel->greenArrowUp, UIBorderThickness, osState.mousePos, false);
				Render(panel->greenArrowDown, UIBorderThickness, osState.mousePos, false);

				// Blue
				DrawRectangleBorder(UnpackRectangle(panel->blue.container), UIBorderThickness, 0, 0, 0);
				Render(panel->blue);
				RenderText("Blue", Null, GetTopRight(panel->blueArrowUp.rectangle).x + ColourPanelEdgeOffset, GetTextRectangle(panel->blue).bottom, panel->blue.textHeight, false);
				Render(panel->blueArrowUp, UIBorderThickness, osState.mousePos, false);
				Render(panel->blueArrowDown, UIBorderThickness, osState.mousePos, false);
				
				// if(panel->updatingCurrentColour == true || panel->updatingSlider == true)
				// 	SetColourPanelRGBHexText(panel->currentColour);
				DrawRectangleBorder(UnpackRectangle(panel->hex.container), UIBorderThickness, 0, 0, 0);
				Render(panel->hex);
				
				// Render arrows
				{
					button* arrows[] = { &panel->redArrowUp, &panel->redArrowDown, &panel->greenArrowUp, &panel->greenArrowDown, &panel->blueArrowUp, &panel->blueArrowDown };
					ForAll(GetArrayLength(arrows)) {
						button* a = arrows[it];
						f32 left = a->rectangle.left + a->rectangle.width / 3;
						f32 right = a->rectangle.left + a->rectangle.width * 2 / 3;
						f32 bottom = a->rectangle.bottom + a->rectangle.height / 3;
						f32 top = a->rectangle.bottom + a->rectangle.height * 2 / 3;
						glBegin(GL_TRIANGLE_FAN);
						glColor3f(1.0f, 0, 0);
						if(it % 2 == 0) {
							glVertex2f(left, bottom);
							glVertex2f(right, bottom);
							glVertex2f(left + (right - left) / 2, top);
						}
						else {
							glVertex2f(left, top);
							glVertex2f(right, top);
							glVertex2f(left + (right - left) / 2, bottom);
						}
						glEnd();
					}
				}
			}

			// Favourites
			{
				ForAll(GetArrayLength(panel->favourites)) {
					auto* f = panel->favourites + it;
					if(f->inited == true)
						DrawCircleFull(UnpackVector(f->center), f->radius, UnpackColourUI8(f->colour), 1);
					else
						DrawCircleFull(UnpackVector(f->center), f->radius, 255, 255, 255, 1);
					DrawCircleBorder(UnpackVector(f->center), f->radius, UIBorderThickness, 0, 0, 0);
				}
				
				if(panel->favouriteSelected != Null) {
					Assert(panel->favouriteSelected - 1 < GetArrayLength(panel->favourites));
					auto* f = panel->favourites + panel->favouriteSelected - 1;
					DrawCircleBorder(UnpackVector(f->center), f->radius * 1.25f, UIBorderThickness , 0, 0, 0);
				}
				
				Render(panel->save, UIBorderThickness, osState.mousePos, true);
				DrawRectangleBorder(UnpackRectangle(panel->save.rectangle), UIBorderThickness, 0, 0, 0);
			}

			// OK & cancel buttons
			Render(panel->ok, UIBorderThickness, osState.mousePos, true);
			Render(panel->cancel, UIBorderThickness, osState.mousePos, true);
		}
		
		// Draw cursor if needed
		if(TextIsBeingUpdated() == true) {
			SetGUIProjectionMatrix();
			if(TitleIsBeingUpdated() == false)
				SetCanvasProjetionMatrix();

			f32 alpha = GetCursorAlphaValue();
			vector cursorPos = GetTextRectangle(*GetCurrentTextBody()).pos + GetCursorPos();
			
			glLineWidth(2);
			glColor4f(0, 0, 0, alpha);
			glBegin(GL_LINES);
			glVertex2f(cursorPos.x, cursorPos.y);
			glVertex2f(cursorPos.x, cursorPos.y + GetCurrentTextBody()->textHeight);
			glEnd();
			AssertOpenGL();
		}

		Win32EndGUIUpdateLoop(osState);
	}

	return 0;
}