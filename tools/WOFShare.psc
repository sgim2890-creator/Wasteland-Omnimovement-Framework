Scriptname WOFShare Native Hidden

; Positive transaction IDs address the candidate. Negative IDs address
; the corresponding before-image during rollback. Settings use raw WOF
; IDs without a section suffix. Operation and list +100 request English.
Int Function Begin(Int op, Int slot, Int category) Global Native
Bool Function Put(Int tx, String key, Float value) Global Native
Bool Function Name(Int tx, String title, String description, String author) Global Native
Int Function Prepare(Int tx) Global Native
Float Function Read(Int tx, String key) Global Native
Bool Function Check(Int tx, String key, Float value) Global Native
String Function End(Int tx, Bool success) Global Native
String Function ListSlots(Int page) Global Native
