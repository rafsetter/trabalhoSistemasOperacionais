// CPUPage.cpp : implementation file
//

#include "pch.h"
#include "HardwareInfo.h"
#include "afxdialogex.h"
#include "CPUPage.h"
#include <vector>
#include <string>


// CPUPage dialog

IMPLEMENT_DYNAMIC(CPUPage, CDialogEx)

CPUPage::CPUPage(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CPU_INFO_DIALOG, pParent)
{

}

CPUPage::~CPUPage()
{
}

void CPUPage::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_EDIT_MODELO, m_modelo);
	DDX_Control(pDX, IDC_EDIT_FABRICANTE, m_fabricante);
	DDX_Control(pDX, IDC_EDIT_ARQUITETURA, m_arquitetura);
	DDX_Control(pDX, IDC_EDIT_SOCKET, m_socket);
	DDX_Control(pDX, IDC_EDIT_NO_CORES, m_cores);
	DDX_Control(pDX, IDC_EDIT_NO_THREADS, m_threads);
	DDX_Control(pDX, IDC_EDIT_CACHE_L1, m_l1);
	DDX_Control(pDX, IDC_EDIT_CACHE_L2, m_l2);
	DDX_Control(pDX, IDC_EDIT_CACHE_L3, m_l3);
	DDX_Control(pDX, IDC_EDIT_CACHE_L4, m_l4);
	DDX_Control(pDX, IDC_STATIC_LOGO_PLACEHOLDER, m_logoPlaceholder);
}


BEGIN_MESSAGE_MAP(CPUPage, CDialogEx)
    ON_WM_PAINT()
END_MESSAGE_MAP()


// CPUPage message handlers

BOOL CPUPage::OnInitDialog()
{
	CDialogEx::OnInitDialog();
    LoadCPUData();
	LoadManufacturerLogo();
	// TODO:  Add extra initialization here

	return TRUE;  // return TRUE unless you set the focus to a control
	// EXCEPTION: OCX Property Pages should return FALSE
}

void CPUPage::LoadManufacturerLogo()
{
    // Carrega o PNG diretamente do resource
    HRSRC hResource;

    CString manufacturer;
    m_fabricante.GetWindowText(manufacturer);

    if (manufacturer.Find(L"AMD") != -1)
    {
        hResource = FindResource(
            AfxGetResourceHandle(),
            MAKEINTRESOURCE(IDB_AMD),
            L"PNG"
        );
    } 
    else
    {
        hResource = FindResource(
            AfxGetResourceHandle(),
            MAKEINTRESOURCE(IDB_INTEL),
            L"PNG"
        );
    }

    if (!hResource)
        return;

    HGLOBAL hLoaded = LoadResource(
        AfxGetResourceHandle(),
        hResource
    );

    if (!hLoaded)
        return;

    DWORD size = SizeofResource(
        AfxGetResourceHandle(),
        hResource
    );

    if (size == 0)
        return;

    HGLOBAL hBuffer = GlobalAlloc(GMEM_MOVEABLE, size);

    if (!hBuffer)
        return;

    void* pBuffer = GlobalLock(hBuffer);

    if (!pBuffer)
    {
        GlobalFree(hBuffer);
        return;
    }

    CopyMemory(
        pBuffer,
        LockResource(hLoaded),
        size
    );

    GlobalUnlock(hBuffer);

    IStream* pStream = nullptr;

    if (CreateStreamOnHGlobal(hBuffer, TRUE, &pStream) != S_OK)
    {
        GlobalFree(hBuffer);
        return;
    }

    if (m_manufacturerLogo.Load(pStream) != S_OK)
    {
        pStream->Release();
        return;
    }

    pStream->Release();

    m_logoPlaceholder.Invalidate();
}

static void SetEditText(CEdit& edit, const CString& value)
{
    edit.SetWindowText(value);
}

void CPUPage::LoadCPUData()
{
    int cpuInfo[4] {};

    // ============================================================
    // Fabricante
    // ============================================================

    __cpuid(cpuInfo, 0);

    char vendor[13] {};

    memcpy(vendor + 0, &cpuInfo[1], sizeof(int)); // EBX
    memcpy(vendor + 4, &cpuInfo[3], sizeof(int)); // EDX
    memcpy(vendor + 8, &cpuInfo[2], sizeof(int)); // ECX

    CString manufacturer(vendor);

    SetEditText(m_fabricante, manufacturer);


    // ============================================================
    // Modelo / nome comercial
    // ============================================================

    char brand[49] {};

    __cpuid(cpuInfo, 0x80000000);

    unsigned int maxExtendedLeaf = cpuInfo[0];

    if (maxExtendedLeaf >= 0x80000004)
    {
        int* data = reinterpret_cast<int*>(brand);

        __cpuid(data + 0, 0x80000002);
        __cpuid(data + 4, 0x80000003);
        __cpuid(data + 8, 0x80000004);

        brand[48] = '\0';
    }

    CString model(brand);
    model.Trim();

    SetEditText(m_modelo, model);


    // ============================================================
    // Arquitetura
    // ============================================================

    SYSTEM_INFO systemInfo {};
    GetNativeSystemInfo(&systemInfo);

    CString architecture;

    switch (systemInfo.wProcessorArchitecture)
    {
        case PROCESSOR_ARCHITECTURE_AMD64:
            architecture = L"x64";
            break;

        case PROCESSOR_ARCHITECTURE_INTEL:
            architecture = L"x86";
            break;

        case PROCESSOR_ARCHITECTURE_ARM64:
            architecture = L"ARM64";
            break;

        case PROCESSOR_ARCHITECTURE_ARM:
            architecture = L"ARM";
            break;

        default:
            architecture = L"Unknown";
            break;
    }

    SetEditText(m_arquitetura, architecture);


    // ============================================================
    // Cores / Threads
    // ============================================================

    DWORD length = 0;

    GetLogicalProcessorInformationEx(
        RelationProcessorCore,
        nullptr,
        &length
    );

    std::vector<BYTE> buffer(length);

    auto* processorInfo =
        reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
            buffer.data()
            );

    if (GetLogicalProcessorInformationEx(
        RelationProcessorCore,
        processorInfo,
        &length))
    {
        DWORD offset = 0;
        int physicalCores = 0;
        int logicalThreads = 0;

        while (offset < length)
        {
            auto* entry =
                reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
                    buffer.data() + offset
                    );

            if (entry->Relationship == RelationProcessorCore)
            {
                physicalCores++;

                for (WORD group = 0;
                    group < entry->Processor.GroupCount;
                    group++)
                {
                    logicalThreads +=
                        static_cast<int>(
                            __popcnt64(
                                entry->Processor.GroupMask[group].Mask
                            )
                            );
                }
            }

            offset += entry->Size;
        }

        SetEditText(
            m_cores,
            CString(std::to_wstring(physicalCores).c_str())
        );

        SetEditText(
            m_threads,
            CString(std::to_wstring(logicalThreads).c_str())
        );
    }


    SetEditText(m_l1, _T("N/A"));  // TODO
    SetEditText(m_l2, _T("N/A"));  // TODO
    SetEditText(m_l3, _T("N/A"));  // TODO
    SetEditText(m_l4, _T("N/A"));  // TODO
    SetEditText(m_socket, L"N/A"); // TODO
}

void CPUPage::OnPaint()
{
    CPaintDC dc(this);

    if (m_manufacturerLogo.IsNull())
        return;

    CRect rect;
    m_logoPlaceholder.GetWindowRect(&rect);

    ScreenToClient(&rect);

    // Mantém a proporção da imagem
    int imageWidth = m_manufacturerLogo.GetWidth();
    int imageHeight = m_manufacturerLogo.GetHeight();

    double scaleX = static_cast<double>(rect.Width()) / imageWidth;
    double scaleY = static_cast<double>(rect.Height()) / imageHeight;

    double scale = min(scaleX, scaleY);

    int width = static_cast<int>(imageWidth * scale);
    int height = static_cast<int>(imageHeight * scale);

    // Centraliza
    int x = rect.left + (rect.Width() - width) / 2;
    int y = rect.top + (rect.Height() - height) / 2;

    m_manufacturerLogo.Draw(
        dc.GetSafeHdc(),
        x,
        y,
        width,
        height
    );
}
