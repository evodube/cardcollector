Scriptname CardCollector Hidden Native
{Card Collector' functions, for other mods too (CardCollector.dll)}

; Opens one pack the player carries (a form of CardCollector.esp). False if they have none or its card set isn't installed.
Bool Function OpenPack(Form akPack) Global Native

; Shows the collection
Function OpenCollection() Global Native

; How many different cards the player has, and how many there are
Int Function GetCollected() Global Native
Int Function GetTotal() Global Native
