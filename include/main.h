#pragma once

//
// DEPENDENCIES
//


//
// FORWARD DECLARATIONS
//


//
// ENUMS
//

typedef enum enumOfHwnds : int // To keep track of all window handles.
{
    mainWindow,

    staticStart,
        staticInputSpacerLine   = staticStart, // Fix index
        staticInputSpacerText,
        staticOutputSpacerLine,
        staticOutputSpacerText,
        staticOutFileSpacerLine,
        staticOutFileSpacerText,
        staticSettingsSpacerLine,
        staticSettingsSpacerText,
        staticFilenameBorder,
        staticFilenameBkgnd,
        staticPathStripBorder,
        staticPathStripBkgnd,
        staticOutDirBorder,
        staticOutDirBkgnd,
    staticEnd,

    richEditStart               = staticEnd, // Fix index
        richEditInput           = staticEnd, // Fix index
        richEditOutput,
        richEditConsole,
    richEditEnd,

    radioButtonStart            = richEditEnd, // Fix index
        radioButtonHTML         = richEditEnd, // Fix index
        radioButtonCSS,
        radioButtonJS,
        radioButtonAutodetect,
        radioButtonNoOutFile,
        radioButtonOutFileStrip,
        radioButtonOutFilePath,
    radioButtonEnd,

    buttonStart                 = radioButtonEnd, // Fix index
        buttonFiles             = radioButtonEnd, // Fix index
        buttonOutDir,
        buttonLoad,
        buttonSave,
        buttonGo,
    buttonEnd,

    checkboxStart               = buttonEnd, // Fix index
        checkboxFallbackToPrev   = buttonEnd, // Fix index
        checkboxMangle,
        checkboxRandomMangle,
        checkboxFilename,
    checkboxEnd,

    editStart                   = checkboxEnd, // Fix index
        editFilename            = checkboxEnd, // Fix index
        editPathStrip,
        editOutDir,
    editEnd,
    
    // This must always be last. It tells us the size of the array.
    countOfHwnd                 = editEnd // Fix index
} enumOfHwnds;

static_assert(staticStart       == mainWindow + 1, "ERROR: Mangled enum, detected gap after mainWindow");
static_assert(richEditStart     == staticEnd,      "ERROR: Mangled enum, detected gap between Static and RichEdit");
static_assert(radioButtonStart  == richEditEnd,    "ERROR: Mangled enum, detected gap between RichEdit and RadioButton");
static_assert(buttonStart       == radioButtonEnd, "ERROR: Mangled enum, detected gap between RadioButton and Button");
static_assert(checkboxStart     == buttonEnd,      "ERROR: Mangled enum, detected gap between Button and Checkbox");
static_assert(editStart         == checkboxEnd,    "ERROR: Mangled enum, detected gap between Checkbox and Edit");
static_assert(countOfHwnd       == editEnd,        "ERROR: Mangled enum, detected gap between Edit and Count");

//
// CONFIGURATION CONSTANTS
//

static constexpr char MAIN_WINDOW_NAME[] = "WinRepoToPrompt";

//
// TYPEDEFS
//


//
// STRUCTS
//


//
// FUNCTION PROTOTYPES
//

int main(void);
void loop(void);
void workLoop(void);






