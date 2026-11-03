with open("Source/CausalWorld/Private/Simulation/WorldSimulation.cpp", "r", encoding="utf-8") as f:
    c = f.read()

# Update ExportDeltaSave to export ActorDeltas, DeadEntities, EntityHealth
old_export_tail = """\t// BountyLedger
\tTSharedRef<FJsonObject> BountyObj = MakeShared<FJsonObject>();
\tfor (const auto& Pair : AuthoritativeState->BountyLedger)
\t{
\t\tBountyObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
\t}
\tRootObject->SetObjectField(TEXT("BountyLedger"), BountyObj);

\tTSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJsonString);
\treturn FJsonSerializer::Serialize(RootObject, Writer);"""

new_export_tail = """\t// BountyLedger
\tTSharedRef<FJsonObject> BountyObj = MakeShared<FJsonObject>();
\tfor (const auto& Pair : AuthoritativeState->BountyLedger)
\t{
\t\tBountyObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
\t}
\tRootObject->SetObjectField(TEXT("BountyLedger"), BountyObj);

\t// ActorDeltas (Player & World Actor locations/rotations)
\tTArray<TSharedPtr<FJsonValue>> DeltasArray;
\tfor (const FActorDeltaRecord& Rec : AuthoritativeState->ActorDeltas)
\t{
\t\tTSharedRef<FJsonObject> RecObj = MakeShared<FJsonObject>();
\t\tRecObj->SetStringField(TEXT("ActorID"), Rec.ActorPersistentID.ToString());
\t\tRecObj->SetBoolField(TEXT("bPickedUp"), Rec.bPickedUp);
\t\tRecObj->SetBoolField(TEXT("bPositionModified"), Rec.bPositionModified);
\t\tRecObj->SetNumberField(TEXT("LocX"), Rec.ModifiedLocation.X);
\t\tRecObj->SetNumberField(TEXT("LocY"), Rec.ModifiedLocation.Y);
\t\tRecObj->SetNumberField(TEXT("LocZ"), Rec.ModifiedLocation.Z);
\t\tRecObj->SetNumberField(TEXT("Pitch"), Rec.ModifiedRotation.Pitch);
\t\tRecObj->SetNumberField(TEXT("Yaw"), Rec.ModifiedRotation.Yaw);
\t\tRecObj->SetNumberField(TEXT("Roll"), Rec.ModifiedRotation.Roll);
\t\tDeltasArray.Add(MakeShared<FJsonValueObject>(RecObj));
\t}
\tRootObject->SetArrayField(TEXT("ActorDeltas"), DeltasArray);

\t// DeadEntities
\tTArray<TSharedPtr<FJsonValue>> DeadArray;
\tfor (const FName& DeadID : AuthoritativeState->DeadEntities)
\t{
\t\tDeadArray.Add(MakeShared<FJsonValueString>(DeadID.ToString()));
\t}
\tRootObject->SetArrayField(TEXT("DeadEntities"), DeadArray);

\tTSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJsonString);
\treturn FJsonSerializer::Serialize(RootObject, Writer);"""

if "\r\n" in c:
    old_export_tail = old_export_tail.replace("\n", "\r\n")
    new_export_tail = new_export_tail.replace("\n", "\r\n")

if old_export_tail in c:
    c = c.replace(old_export_tail, new_export_tail, 1)
    print("ExportDeltaSave updated with ActorDeltas & DeadEntities.")
else:
    print("Warning: old_export_tail not found!")

# Update ImportDeltaSave to restore ActorDeltas and DeadEntities
old_import_tail = """\t// Restore BountyLedger
\tconst TSharedPtr<FJsonObject>* BountyObj;
\tif (RootObject->TryGetObjectField(TEXT("BountyLedger"), BountyObj))
\t{
\t\tAuthoritativeState->BountyLedger.Empty();
\t\tfor (const auto& Pair : (*BountyObj)->Values)
\t\t{
\t\t\tAuthoritativeState->BountyLedger.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
\t\t}
\t}

\tEmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Save.Restored"), false), FName(TEXT("System")), NAME_None, TEXT("{\\"Status\\":\\"Success\\"}"));
\treturn true;"""

new_import_tail = """\t// Restore BountyLedger
\tconst TSharedPtr<FJsonObject>* BountyObj;
\tif (RootObject->TryGetObjectField(TEXT("BountyLedger"), BountyObj))
\t{
\t\tAuthoritativeState->BountyLedger.Empty();
\t\tfor (const auto& Pair : (*BountyObj)->Values)
\t\t{
\t\t\tAuthoritativeState->BountyLedger.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
\t\t}
\t}

\t// Restore ActorDeltas
\tconst TArray<TSharedPtr<FJsonValue>>* DeltasArray;
\tif (RootObject->TryGetArrayField(TEXT("ActorDeltas"), DeltasArray))
\t{
\t\tAuthoritativeState->ActorDeltas.Empty();
\t\tfor (const auto& Val : *DeltasArray)
\t\t{
\t\t\tTSharedPtr<FJsonObject> RecObj = Val->AsObject();
\t\t\tif (RecObj.IsValid())
\t\t{
\t\t\t\tFActorDeltaRecord Rec;
\t\t\t\tRec.ActorPersistentID = FName(*RecObj->GetStringField(TEXT("ActorID")));
\t\t\t\tRec.bPickedUp = RecObj->GetBoolField(TEXT("bPickedUp"));
\t\t\t\tRec.bPositionModified = RecObj->GetBoolField(TEXT("bPositionModified"));
\t\t\t\tRec.ModifiedLocation.X = RecObj->GetNumberField(TEXT("LocX"));
\t\t\t\tRec.ModifiedLocation.Y = RecObj->GetNumberField(TEXT("LocY"));
\t\t\t\tRec.ModifiedLocation.Z = RecObj->GetNumberField(TEXT("LocZ"));
\t\t\t\tRec.ModifiedRotation.Pitch = RecObj->GetNumberField(TEXT("Pitch"));
\t\t\t\tRec.ModifiedRotation.Yaw = RecObj->GetNumberField(TEXT("Yaw"));
\t\t\t\tRec.ModifiedRotation.Roll = RecObj->GetNumberField(TEXT("Roll"));
\t\t\t\tAuthoritativeState->ActorDeltas.Add(Rec);
\t\t\t}
\t\t}
\t}

\t// Restore DeadEntities
\tconst TArray<TSharedPtr<FJsonValue>>* DeadArray;
\tif (RootObject->TryGetArrayField(TEXT("DeadEntities"), DeadArray))
\t{
\t\tAuthoritativeState->DeadEntities.Empty();
\t\tfor (const auto& Val : *DeadArray)
\t\t{
\t\t\tAuthoritativeState->DeadEntities.Add(FName(*Val->AsString()));
\t\t}
\t}

\tEmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Save.Restored"), false), FName(TEXT("System")), NAME_None, TEXT("{\\"Status\\":\\"Success\\"}"));
\treturn true;"""

if "\r\n" in c:
    old_import_tail = old_import_tail.replace("\n", "\r\n")
    new_import_tail = new_import_tail.replace("\n", "\r\n")

if old_import_tail in c:
    c = c.replace(old_import_tail, new_import_tail, 1)
    print("ImportDeltaSave updated with ActorDeltas & DeadEntities.")
else:
    print("Warning: old_import_tail not found!")

with open("Source/CausalWorld/Private/Simulation/WorldSimulation.cpp", "w", encoding="utf-8") as f:
    f.write(c)

print("WorldSimulation.cpp updated successfully.")
