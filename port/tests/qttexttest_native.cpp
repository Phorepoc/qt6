// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qttexttest_native.cpp -- the other side: editors of the framework that copy and paste, a query with an editor, the skin server
#include <e32base.h>
#include <coemain.h>
#include <eikenv.h>
#include <eikedwin.h>
#include <aknquerydialog.h>
#include <aknquerycontrol.h>
#include <aknappui.h>
#include <avkon.hrh>
#include <avkon.rsg>
#include <e32property.h>
#include <avkoninternalcrkeys.h>
#include <aknssrvclient.h>

// The query's own editor pastes when it opens (aPaste), and copies its whole content when it closes with OK
class CQuery : public CAknTextQueryDialog
	{
public:
	CQuery(TDes& aText, TBool aClipboard) : CAknTextQueryDialog(aText, ENoTone), iClipboard(aClipboard) {}
private:
	CEikEdwin* Editor() { return QueryControl()->iEdwin; }
	void PostLayoutDynInitL()
		{
		CAknTextQueryDialog::PostLayoutDynInitL();
		if (iClipboard && Editor())
			Editor()->ClipboardL(CEikEdwin::EPaste);
		}
	TBool OkToExitL(TInt aButton)
		{
		if (iClipboard && Editor() && aButton != EAknSoftkeyCancel)
			{
			Editor()->SelectAllL();
			Editor()->ClipboardL(CEikEdwin::ECopy);
			}
		return CAknTextQueryDialog::OkToExitL(aButton);
		}
	TBool iClipboard;
	};

static TInt QueryL(TDes& aTo, TBool aClipboard)
	{
	CQuery* q = new (ELeave) CQuery(aTo, aClipboard);
	q->PrepareLC(R_AVKON_DIALOG_QUERY_VALUE_TEXT);
	q->SetPromptL(_L("An editor of the system"));
	q->SetMaxLength(200);
	return q->RunLD() ? aTo.Length() : KErrCancel;
	}

extern "C" int native_query(unsigned short* aTo, int aMax, int aClipboard)
	{
	TPtr16 to(aTo, aMax);
	TInt n = 0;
	TRAPD(r, n = QueryL(to, aClipboard));
	return r != KErrNone ? r : n;
	}

// As on a device without a keyboard: the FEP then opens the on-screen input (iQwertyModeStatusProperty in AknFep)
extern "C" int native_no_keyboard(void)
	{
	return RProperty::Set(KCRUidAvkon, KAknQwertyInputModeActive, 0);
	}

extern "C" int native_orientation(int aUpright)
	{
	TRAPD(r, static_cast<CAknAppUi*>(CEikonEnv::Static()->EikAppUi())->SetOrientationL(aUpright ? CAknAppUiBase::EAppUiOrientationPortrait
		: CAknAppUiBase::EAppUiOrientationLandscape));
	return r;
	}

extern "C" int native_theme(int aWhich)
	{
	static const TInt K[] = { 0xe7016b31, 0x2000b12d, 0x101f84b9, 0xe7016b33 };		// the folders of the skins in the image
	RAknsSrvSession s;
	TInt r = s.Connect();
	if (r != KErrNone)
		return r;
	TAknsPkgID id;
	id.Set(TUid::Uid(K[aWhich]));
	r = s.SetAllDefinitionSets(id);
	s.Close();
	return r;
	}
