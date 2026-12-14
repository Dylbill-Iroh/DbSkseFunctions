scriptname DbSkseArray_ObjectReference hidden 
; To create these array functions for different papyrus types, duplicate this script, 
; rename it and and replace all of ObjectReference with a new type you want these array functions for, E.G TextureSet
; Compile the script and copy the source .psc file to Data/Scripts/Source/DbSkseArrays/ 
; IMPORTANT!!! You can change the type or add ArrayAs functions, but don't change the ObjectReferenceatting because 
; the plugin gets papyrus types by reading this source .psc file. Specifically, no spaces between the function name and first left parentheses "("
; That is how the DbSkseFunctions.dll knows to register the functions and what type to register functions as.
; In your mod's download, include the .pex files for these scripts in Data/Scripts folder like you would a normal script. 
; Also include the Data/Scripts/Source/DbSkseArrays/ folder with the new source .psc files or the functions here won't work.
; You can only have one array type per script. If you need more types, duplicate more of these scripts in the same manner.
; The exception is that you can add as many ArrayAs functions as you like, as long as the types are compatible. More details below.
; Custom user made types are not supported. Only vanilla types are supported, E.G types found in
; ObjectReferenceType.psc as well as Alias, ReferenceAlias, LocationAlias and ActiveMagicEffect

; Create a new array of size, filled with optional filler.
ObjectReference[] Function Create(int size, ObjectReference filler = none) Global Native 

; Resize the passed in array. If the size is larger, fills the new indexes with filler. 
ObjectReference[] Function Resize(ObjectReference[] arr, int size, ObjectReference filler = none) Global Native

; Merge the two arrays and return the new array containing both array's elements.
ObjectReference[] Function Merge(ObjectReference[] arr_A, ObjectReference[] arr_B) Global Native

; Returns a sub section of the passed in array indicated by a starting and ending index.
; The default argument "int endIndex = -1" clamps the to the end of the array. Equivalent of setting EndIndex = (ArrayValues.Length - 1)
ObjectReference[] function Slice(ObjectReference[] ArrayValues, int startIndex, int endIndex = -1) global native

; Add the toPush ObjectReference to the end of the arr, increasing its size.
ObjectReference[] Function Push(ObjectReference[] arr, ObjectReference toPush) Global Native 

; insert the toInsert ObjectReference into the array, increasing its size. If the index is out of bound, puts the ObjectReference at the end of the array.
ObjectReference[] Function Insert(ObjectReference[] arr, ObjectReference toInsert, int index) global native

; Remove the toRemove ObjectReference from the array, decreasing its size. If all is true, remove all instances, otherwise, remove the first found instance.
ObjectReference[] Function Remove(ObjectReference[] arr, ObjectReference toRemove, bool all = true) global native

; remove the element at the index in the array, decreasing its size. If the index is out of bounds, removes the last element in the array.
ObjectReference[] Function RemoveAt(ObjectReference[] arr, int index) Global Native 

; remove all duplicates from the arr, making each element in the arr unique, and return the new array.
ObjectReference[] Function RemoveDuplicates(ObjectReference[] arr) Global Native 

; returns new array that contains the ObjectReferences of the passed in akObjectReferences array, but sorted. 
; Sort options are as follows. Note, to sort by editor Id reliably, po3 tweaks must be installed.
; 1 = by ObjectReference name ascending, 
; 2 = by ObjectReference name descending, 
; 3 = by ObjectReference editor Id name ascending,
; 4 = by ObjectReference editor Id name descending,
; 5 = by ObjectReference Id ascending, 
; 6 = by ObjectReference Id descending
ObjectReference[] Function Sort(ObjectReference[] arr, int sortOption) Global Native 

; Get the strings for the passed in array. mode options are:
; 1 = ObjectReference names
; 2 = editor names 
; 3 = IDs as hexidecimal (ObjectReferenceId or ObjectReferenceId)
; SortOptions are: 
; 1 = not sorted 
; 2 = sorted ascending 
; 3 = sorted descending
String[] Function GetStrings(ObjectReference[] arr, int mode, int sortOption, string nullName = "NONE", string emptyName = " - ")  Global Native 

; count the number of times the item appears in the array.
int Function Count(ObjectReference[] arr, ObjectReference item) Global Native 

; return true if all of the elements in arr_A equal the elements in arr_B.
bool function IsEqual(ObjectReference[] arr_A, ObjectReference[] arr_B) Global Native 

; for linking arrays. Return an int array that contains all indexes in arr that match the value
; use with RemoveIndexes to remove all of value from the same arr, and remove the same indexes from another array.
; See the DbSkseMap_Alias_ObjectReference.psc script for example usage.
int[] function GetIndexes(ObjectReference[] arr, ObjectReference value) global native

; for linking arrays. Returns an int array containing all indexes of duplicate elements in the arr.
; use with RemoveIndexes to remove all duplicates from the same arr, and remove the same indexes from another array.
; See the DbSkseMap_Alias_ObjectReference.psc script for example usage.
int[] function GetRemoveDuplicatesIndexes(ObjectReference[] arr) global native

; Removes all indexes in the arr. Example, if indexes contains [0] = 2, [1] = 7, 
; Removes the elements that are currently at [2] and [7] from the arr. 
; See the DbSkseMap_Alias_ObjectReference.psc script for example usage.
ObjectReference[] Function RemoveIndexes(ObjectReference[] arr, int[] indexes) Global Native 

; for linking arrays, get new sorted index for the arr. 
; See the DbSkseMap_Alias_ObjectReference.psc script for example usage.
;  Sort options are as follows. Note, to sort by editor Id reliably, po3 tweaks must be installed.
;  1 = by ObjectReference name ascending, 
;  2 = by ObjectReference name descending, 
;  3 = by ObjectReference editor Id name ascending,
;  4 = by ObjectReference editor Id name descending,
;  5 = by ObjectReference Id ascending, 
;  6 = by ObjectReference Id descending
int[] Function GetSortIndexes(ObjectReference[] arr, int sortOption) Global Native 

; See the DbSkseMap_Alias_ObjectReference.psc script for example usage.
ObjectReference[] Function SortByIndexes(ObjectReference[] arr, int[] indexes) Global Native 

; Get the indexes of the postChangedArr in the original preChangedArr. Allows to alter another array the exact same way the preChangedArr was altered.
; See DbSkseArray_Form.GetChangedIndexes for an example.
int[] Function GetChangedIndexes(ObjectReference[] preChangedArr, ObjectReference[] posChangedArr) Global Native 

; Filter arr by indexes and return new array. See DbSkseArray_Form.GetChangedIndexes for more info.
ObjectReference[] Function ChangeByIndexes(ObjectReference[] arr, int[] indexes) Global Native

; if foundIn == false, returns a new array that contains the elements of arr_B not found in arr_A.
; If foundIn == true, returns a new array that contains the elements of arr_B that are found in arr_A.
; The return array can contain duplicates. Use RemoveDuplicates after for a unique array.
ObjectReference[] Function GetFoundElements(ObjectReference[] arr_A, ObjectReference[] arr_B, bool foundIn = true) Global Native

;  ArrayAs functions, returns a new array where each element of the passed in array is cast as the return type. 
;  If removeNoneArrElements, any none entry in the passed in array is removed from the return array. 
;  If removeFailedToConvertElements, any valid entry in the passed in array that fails to convert to the return type is removed from the return array.
;  You can add as many ArrayAs functions here as you want, converting from any compatible type. 
;  Only vanilla types are supported. Any type found in ObjectReferenceType.psc plus bool, int, float, string, ObjectReference, Alias and ActiveMagicEffect.
;  Make sure the new function names contain ArrayAs.

;  Cast all ObjectReference array elements to Form and return new array.
Form[] Function ArrayAsForm(ObjectReference[] arr, bool removeNoneArrElements = false, bool removeFailedToConvertElements = false) Global Native
