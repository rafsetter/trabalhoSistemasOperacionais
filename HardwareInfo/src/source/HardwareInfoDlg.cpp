
// HardwareInfoDlg.cpp : implementation file
//

#include "pch.h"
#include "framework.h"
#include "HardwareInfo.h"
#include "HardwareInfoDlg.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


// CHardwareInfoDlg dialog



CHardwareInfoDlg::CHardwareInfoDlg(CWnd* pParent /*=nullptr*/)
	: CDialog(IDD_HARDWAREINFO_DIALOG, pParent)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CHardwareInfoDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST_PAGES, m_Pages);
}

BEGIN_MESSAGE_MAP(CHardwareInfoDlg, CDialog)
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_LBN_SELCHANGE(IDC_LIST_PAGES, &CHardwareInfoDlg::OnChangePages)
END_MESSAGE_MAP()


// CHardwareInfoDlg message handlers

BOOL CHardwareInfoDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	// Set the icon for this dialog.  The framework does this automatically
	//  when the application's main window is not a dialog
	SetIcon(m_hIcon, TRUE);			// Set big icon
	SetIcon(m_hIcon, FALSE);		// Set small icon

	m_CPUPage.Create(IDD_CPU_INFO_DIALOG, this);
	m_GraphicsPage.Create(IDD_GRAPHICS_INFO_DIALOG, this);

	CRect rect;
	GetDlgItem(IDC_PAGE_PLACEHOLDER)->GetWindowRect(&rect);
	ScreenToClient(&rect);
	m_CPUPage.MoveWindow(&rect);
	m_GraphicsPage.MoveWindow(&rect);

    m_CPUPage.ShowWindow(SW_SHOW);
    m_GraphicsPage.ShowWindow(SW_HIDE);

    m_Pages.AddString(_T("CPU"));
    m_Pages.AddString(_T("Graphics"));

    m_Pages.SelectString(0, _T("CPU"));

	// TODO: Add extra initialization here

	return TRUE;  // return TRUE  unless you set the focus to a control
}

// If you add a minimize button to your dialog, you will need the code below
//  to draw the icon.  For MFC applications using the document/view model,
//  this is automatically done for you by the framework.

void CHardwareInfoDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // device context for painting

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// Center icon in client rectangle
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// Draw the icon
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialog::OnPaint();
	}
}

// The system calls this function to obtain the cursor to display while the user drags
//  the minimized window.
HCURSOR CHardwareInfoDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}


void CHardwareInfoDlg::OnChangePages()
{
	CString selectedPage;
    m_Pages.GetText(m_Pages.GetCurSel(), selectedPage);

	if (selectedPage == _T("CPU"))
	{
        m_CPUPage.ShowWindow(SW_SHOW);
        m_GraphicsPage.ShowWindow(SW_HIDE);
	}
	else if (selectedPage == _T("Graphics"))
	{
        m_GraphicsPage.ShowWindow(SW_SHOW);
        m_CPUPage.ShowWindow(SW_HIDE);
	}
}