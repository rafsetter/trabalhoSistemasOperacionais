#pragma once
#include "afxdialogex.h"


// GraphicsPage dialog

class GraphicsPage : public CDialog
{
	DECLARE_DYNAMIC(GraphicsPage)

public:
	GraphicsPage(CWnd* pParent = nullptr);   // standard constructor
	virtual ~GraphicsPage();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_GRAPHICS_INFO_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
};
