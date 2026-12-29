Scriptname CardCollector_OpenPerk Extends Perk Hidden Const
{"Open" on a pack lying about: picks it up the ordinary way (so somebody else's pack is still stealing), then opens it}

Function Fragment_Entry_00(ObjectReference akTargetRef, Actor akActor)
	Actor player = Game.GetPlayer()
	If akTargetRef == None || akActor != player
		Return
	EndIf
	Form pack = akTargetRef.GetBaseObject()
	Int had = player.GetItemCount(pack)
	akTargetRef.Activate(player, True)
	Int tries = 0
	While player.GetItemCount(pack) <= had && tries < 20
		Utility.WaitMenuMode(0.05)
		tries += 1
	EndWhile
	If player.GetItemCount(pack) > had
		CardCollector.OpenPack(pack)
	EndIf
EndFunction
