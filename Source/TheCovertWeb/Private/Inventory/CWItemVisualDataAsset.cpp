// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Inventory/CWItemVisualDataAsset.h"

const UDataTable* UCWItemVisualDataAsset::GetTable() const
{
	if (CachedTable)
	{
		return CachedTable;
	}
	if (VisualTable.IsNull())
	{
		return nullptr;
	}
	UDataTable* Loaded = VisualTable.LoadSynchronous();
	if (Loaded)
	{
		const_cast<UCWItemVisualDataAsset*>(this)->CachedTable = Loaded;
	}
	return Loaded;
}

bool UCWItemVisualDataAsset::IsTableReady() const
{
	const UDataTable* Table = GetTable();
	return Table && Table->GetRowMap().Num() > 0;
}

int32 UCWItemVisualDataAsset::GetRowCount() const
{
	const UDataTable* Table = GetTable();
	return Table ? Table->GetRowMap().Num() : 0;
}

TArray<FCWItemVisualRow*> UCWItemVisualDataAsset::LoadRowsOrdered() const
{
	TArray<FCWItemVisualRow*> Rows;
	const UDataTable* Table = GetTable();
	if (!Table)
	{
		return Rows;
	}
	Table->GetAllRows<FCWItemVisualRow>(TEXT("CWItemVisual.LoadRows"), Rows);
	Rows.StableSort([](const FCWItemVisualRow& A, const FCWItemVisualRow& B)
	{
		return A.Priority < B.Priority;
	});
	return Rows;
}

const FCWItemVisualRow* UCWItemVisualDataAsset::FindProfileForItemId(const FString& ItemId) const
{
	const TArray<FCWItemVisualRow*> Rows = LoadRowsOrdered();
	for (const FCWItemVisualRow* Row : Rows)
	{
		if (!Row)
		{
			continue;
		}
		for (const FString& Keyword : Row->MatchKeywords)
		{
			if (!Keyword.IsEmpty() && ItemId.Contains(Keyword))
			{
				return Row;
			}
		}
	}
	return nullptr;
}

const FCWItemVisualRow* UCWItemVisualDataAsset::FindDefaultProfile() const
{
	const TArray<FCWItemVisualRow*> Rows = LoadRowsOrdered();
	for (const FCWItemVisualRow* Row : Rows)
	{
		if (Row && Row->MatchKeywords.Num() == 0)
		{
			return Row;
		}
	}
	return nullptr;
}

const FCWItemVisualRow* UCWItemVisualDataAsset::FindProfileByName(FName RowName) const
{
	const UDataTable* Table = GetTable();
	if (!Table || RowName.IsNone())
	{
		return nullptr;
	}
	return Table->FindRow<FCWItemVisualRow>(RowName, TEXT("CWItemVisual.ByName"), false);
}
