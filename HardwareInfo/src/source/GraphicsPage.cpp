// GraphicsPage.cpp : implementation file
//

#include "pch.h"
#include "HardwareInfo.h"
#include "afxdialogex.h"
#include "GraphicsPage.h"


// GraphicsPage dialog

IMPLEMENT_DYNAMIC(GraphicsPage, CDialog)

GraphicsPage::GraphicsPage(CWnd* pParent /*=nullptr*/)
	: CDialog(IDD_GRAPHICS_INFO_DIALOG, pParent)
{

}

GraphicsPage::~GraphicsPage()
{
}

void GraphicsPage::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
}


BEGIN_MESSAGE_MAP(GraphicsPage, CDialog)
END_MESSAGE_MAP()


// GraphicsPage message handlers
