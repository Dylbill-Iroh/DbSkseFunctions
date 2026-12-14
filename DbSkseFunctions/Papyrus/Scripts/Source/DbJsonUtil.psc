Scriptname DbJsonUtil hidden 

;/ 
	Like JsonUtil.psc from PapyrusUtil except there is a jsonObjPath argument for more complex / nested structures.
	Also the fileName for these is relative to the root folder. E.G for fileName use "Data/MyFile.json" or "Data/MyFile", the .json is added automatically.
	
	jsonObjPath: object names separated by "/". Example, this:
	DbJsonUtil.SetStringValue("Data/MyMod/MyFile", "JsonObjectList/Object1", "stringKeyA", "Value A")
	DbJsonUtil.SetStringValue("Data/MyMod/MyFile", "JsonObjectList/Object1", "stringKeyB", "Value B")
	DbJsonUtil.SetStringValue("Data/MyMod/MyFile", "JsonObjectList/Object2", "stringKeyA", "Value A")
	
	Will write this to the Data/MyMod/MyFile.json file.
	{
		"JsonObjectList" : 
		{
			"Object1" : 
			{
				"string" : 
				{
					"stringKeyA" : "Value A",
					"stringKeyB" : "Value B"
				}
			},
			"Object2" : 
			{
				"string" : 
				{
					"stringKeyA" : "Value A"
				}
			}
		}
	}
	An empty jsonObjPath "" puts it at the top level, exactly like JsonUtil.
	Missing objects are created when setting values. Object names are found ignoring case, and keep the case they were created with.

	Inside each object, values are grouped by type like JsonUtil: 
	"int", "float", "string", "form", "intList", "floatList", "stringList", "formList".
	KeyNames are not case sensitive (saved in lower case).
	Forms are saved as "0x<local form id>|<plugin name>", or "0x<form id>" for forms created in game.

	- Files are loaded on first use. You don't need to call Load() or Save() unless you need to.
	- When the player saves the game, every file with changes is saved.
	- When the player loads a save, unsaved changes are dropped and files are read from disk again.
	- Json objects are saved with their members in alphabetical order (JsonCpp keeps them sorted).
/;

; ---- files ----

; Read the file from disk again, dropping unsaved changes. Returns false if the file has json errors.
bool function Load(string FileName) global native
bool function Save(string FileName, bool minify = false) global native
; Remove the file from memory, saving it first if saveChanges and it has changes.
bool function Unload(string FileName, bool saveChanges = true, bool minify = false) global native

; Check if the file has changes that haven't been saved yet.
bool function IsPendingSave(string FileName) global native
; Check if the file was loaded without json errors.
bool function IsGood(string FileName) global native
; The json errors of the file, or "" if none.
string function GetErrors(string FileName) global native
; Check if the json file exists on disk.
bool function JsonExists(string FileName) global native

; ---- json objects ----

; Gets all json keys (member names) of the object at jsonObjPath. "" = the top level. Sorted alphabetically. E.G 
; GetAllJsonKeys(file, "JsonObjectList") returns ["Object1", "Object2"]
; GetAllJsonKeys(file, "string") returns the string KeyNames at the top level
; GetAllJsonKeys(file, "JsonObjectList/Object1/string") returns the string KeyNames in Object1
; If fullPaths is true, each key gets its parents' path in front, E.G
; GetAllJsonKeys(file, "JsonObjectList", true) returns ["JsonObjectList/Object1", "JsonObjectList/Object2"]
string[] function GetAllJsonKeys(string FileName, string jsonObjPath, bool fullPaths = true) global native

; Finds keys at any depth under jsonObjPath and returns their full paths. Case insensitive.
; If jsonObjPath == "", searches entire file.
; If exactMatch is true, the key must equal keyToFind. If false, the key must contain keyToFind. E.G:
; FindAllJsonKeys(file, "JsonObjectList", "Object", false) returns ["JsonObjectList/Object1", "JsonObjectList/Object2"]
; FindAllJsonKeys(file, "JsonObjectList", "Object", true) returns []
; FindAllJsonKeys(file, "JsonObjectList", "stringKeyA") returns ["JsonObjectList/Object1/string/stringKeyA", "JsonObjectList/Object2/string/stringKeyA"]
string[] function FindAllJsonKeys(string FileName, string jsonObjPath, string keyToFind, bool exactMatch = true) global native

; Check if the object at jsonObjPath exists.
bool function HasJsonObjPath(string FileName, string jsonObjPath) global native

; Remove the object at jsonObjPath and everything in it. If jsonObjPath == "" it clears the whole file.
bool function ClearJsonObjPath(string FileName, string jsonObjPath) global native

; ---- comments ----

; Add a comment line at the top of the object at jsonObjPath, below its "{" and any comment lines already there.
; jsonObjPath "" = the top of the file, above the first "{", below any comment lines already there.
; " my comment" is saved as "// my comment". "\n" in comment makes several lines.
; E.G AddComment(file, "JsonObjectList", " comment 1")
; Returns false if jsonObjPath doesn't exist, or the object is empty (a comment can only be added once it has something in it), 
; or allowDuplicates is false and HasComment with the exactMatch param is true.
bool function AddComment(string FileName, string jsonObjPath, string comment, bool allowDuplicates = false, bool exactMatch = false) global native

; Returns true if the comment line is at the top of the object at jsonObjPath ("" = the top of the file).
; Ignores case, the "//" and spaces at the start and end: HasComment(file, "JsonObjectList", "comment 1") finds "// comment 1".
; exactMatch false: a comment line that contains comment counts. E.G HasComment(file, "JsonObjectList", "comment", false) finds "// comment 1".
bool function HasComment(string FileName, string jsonObjPath, string comment, bool exactMatch = true) global native

; All comment lines at the top of the object at jsonObjPath ("" = the top of the file), in order,
; without the "//" and the spaces at the start and end. E.G "// comment 1" -> "comment 1".
string[] function GetAllComments(string FileName, string jsonObjPath) global native


; ---- single values ----

int function SetIntValue(string FileName, string jsonObjPath, string KeyName, int value) global native
float function SetFloatValue(string FileName, string jsonObjPath, string KeyName, float value) global native
string function SetStringValue(string FileName, string jsonObjPath, string KeyName, string value) global native
form function SetFormValue(string FileName, string jsonObjPath, string KeyName, form value) global native

int function GetIntValue(string FileName, string jsonObjPath, string KeyName, int missing = 0) global native
float function GetFloatValue(string FileName, string jsonObjPath, string KeyName, float missing = 0.0) global native
string function GetStringValue(string FileName, string jsonObjPath, string KeyName, string missing = "") global native
form function GetFormValue(string FileName, string jsonObjPath, string KeyName, form missing = none) global native

bool function UnsetIntValue(string FileName, string jsonObjPath, string KeyName) global native
bool function UnsetFloatValue(string FileName, string jsonObjPath, string KeyName) global native
bool function UnsetStringValue(string FileName, string jsonObjPath, string KeyName) global native
bool function UnsetFormValue(string FileName, string jsonObjPath, string KeyName) global native

bool function HasIntValue(string FileName, string jsonObjPath, string KeyName) global native
bool function HasFloatValue(string FileName, string jsonObjPath, string KeyName) global native
bool function HasStringValue(string FileName, string jsonObjPath, string KeyName) global native
bool function HasFormValue(string FileName, string jsonObjPath, string KeyName) global native

; ---- lists ----

; Returns the new index, or -1 if allowDuplicate is false and the value is already in the list.
int function IntListAdd(string FileName, string jsonObjPath, string KeyName, int value, bool allowDuplicate = true) global native
int function FloatListAdd(string FileName, string jsonObjPath, string KeyName, float value, bool allowDuplicate = true) global native
int function StringListAdd(string FileName, string jsonObjPath, string KeyName, string value, bool allowDuplicate = true) global native
int function FormListAdd(string FileName, string jsonObjPath, string KeyName, form value, bool allowDuplicate = true) global native

int function IntListGet(string FileName, string jsonObjPath, string KeyName, int index) global native
float function FloatListGet(string FileName, string jsonObjPath, string KeyName, int index) global native
string function StringListGet(string FileName, string jsonObjPath, string KeyName, int index) global native
form function FormListGet(string FileName, string jsonObjPath, string KeyName, int index) global native

; Returns the previous value at index.
int function IntListSet(string FileName, string jsonObjPath, string KeyName, int index, int value) global native
float function FloatListSet(string FileName, string jsonObjPath, string KeyName, int index, float value) global native
string function StringListSet(string FileName, string jsonObjPath, string KeyName, int index, string value) global native
form function FormListSet(string FileName, string jsonObjPath, string KeyName, int index, form value) global native

; Returns how many were removed.
int function IntListRemove(string FileName, string jsonObjPath, string KeyName, int value, bool allInstances = true) global native
int function FloatListRemove(string FileName, string jsonObjPath, string KeyName, float value, bool allInstances = true) global native
int function StringListRemove(string FileName, string jsonObjPath, string KeyName, string value, bool allInstances = true) global native
int function FormListRemove(string FileName, string jsonObjPath, string KeyName, form value, bool allInstances = true) global native

bool function IntListInsertAt(string FileName, string jsonObjPath, string KeyName, int index, int value) global native
bool function FloatListInsertAt(string FileName, string jsonObjPath, string KeyName, int index, float value) global native
bool function StringListInsertAt(string FileName, string jsonObjPath, string KeyName, int index, string value) global native
bool function FormListInsertAt(string FileName, string jsonObjPath, string KeyName, int index, form value) global native

bool function IntListRemoveAt(string FileName, string jsonObjPath, string KeyName, int index) global native
bool function FloatListRemoveAt(string FileName, string jsonObjPath, string KeyName, int index) global native
bool function StringListRemoveAt(string FileName, string jsonObjPath, string KeyName, int index) global native
bool function FormListRemoveAt(string FileName, string jsonObjPath, string KeyName, int index) global native

; Returns the previous size of the list.
int function IntListClear(string FileName, string jsonObjPath, string KeyName) global native
int function FloatListClear(string FileName, string jsonObjPath, string KeyName) global native
int function StringListClear(string FileName, string jsonObjPath, string KeyName) global native
int function FormListClear(string FileName, string jsonObjPath, string KeyName) global native

int function IntListCount(string FileName, string jsonObjPath, string KeyName) global native
int function FloatListCount(string FileName, string jsonObjPath, string KeyName) global native
int function StringListCount(string FileName, string jsonObjPath, string KeyName) global native
int function FormListCount(string FileName, string jsonObjPath, string KeyName) global native

; Returns the index of the first match, or -1. Strings are compared ignoring case.
int function IntListFind(string FileName, string jsonObjPath, string KeyName, int value) global native
int function FloatListFind(string FileName, string jsonObjPath, string KeyName, float value) global native
int function StringListFind(string FileName, string jsonObjPath, string KeyName, string value) global native
int function FormListFind(string FileName, string jsonObjPath, string KeyName, form value) global native

bool function IntListHas(string FileName, string jsonObjPath, string KeyName, int value) global native
bool function FloatListHas(string FileName, string jsonObjPath, string KeyName, float value) global native
bool function StringListHas(string FileName, string jsonObjPath, string KeyName, string value) global native
bool function FormListHas(string FileName, string jsonObjPath, string KeyName, form value) global native

int[] function IntListToArray(string FileName, string jsonObjPath, string KeyName) global native
float[] function FloatListToArray(string FileName, string jsonObjPath, string KeyName) global native
string[] function StringListToArray(string FileName, string jsonObjPath, string KeyName) global native
form[] function FormListToArray(string FileName, string jsonObjPath, string KeyName) global native

; Replace the list with the array.
bool function IntListCopy(string FileName, string jsonObjPath, string KeyName, int[] copy) global native
bool function FloatListCopy(string FileName, string jsonObjPath, string KeyName, float[] copy) global native
bool function StringListCopy(string FileName, string jsonObjPath, string KeyName, string[] copy) global native
bool function FormListCopy(string FileName, string jsonObjPath, string KeyName, form[] copy) global native
