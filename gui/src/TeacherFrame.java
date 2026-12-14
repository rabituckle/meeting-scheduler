import java.awt.BorderLayout;
import java.awt.Color;
import java.awt.Dimension;
import java.awt.FlowLayout;
import java.awt.GridBagConstraints;
import java.awt.GridBagLayout;
import java.awt.Insets;
import java.awt.event.WindowAdapter;
import java.awt.event.WindowEvent;
import java.nio.charset.StandardCharsets;
import java.time.LocalDate;
import java.time.LocalTime;
import java.time.format.DateTimeParseException;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import javax.swing.BorderFactory;
import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JSpinner;
import javax.swing.JSplitPane;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.JTextArea;
import javax.swing.JTextField;
import javax.swing.SpinnerNumberModel;
import javax.swing.SwingWorker;
import javax.swing.event.DocumentEvent;
import javax.swing.event.DocumentListener;
import javax.swing.table.DefaultTableModel;

/**
 * Teacher Dashboard covering:
 * - Declare available time slots (individual, group, or both) -> CREATE_SLOT
 * - Edit available time slots -> EDIT_SLOT
 * - View student-scheduled meetings by date -> VIEW_DAY
 * - Enter/update content (meeting minutes) for ongoing or past meetings -> ADD_MINUTES
 * - Review history of past meetings with each student and associated minutes -> HISTORY
 */
public class TeacherFrame extends JFrame {

    private static final class DailyBookingRow {
        final long slotId;
        final long startTime;
        final long endTime;
        final Map<String, Object> booking;

        DailyBookingRow(long slotId, long startTime, long endTime, Map<String, Object> booking) {
            this.slotId = slotId;
            this.startTime = startTime;
            this.endTime = endTime;
            this.booking = booking;
        }
    }

    private static final class StudentOption {
        final String username; // null means "All Students"
        final String label;

        StudentOption(String username, String label) {
            this.username = username;
            this.label = label;
        }

        @Override
        public String toString() {
            return label;
        }
    }

    private final NetworkClient client;
    private final String host;
    private final int port;
    private final JLabel statusLabel;
    private final CancellationPanel cancellations;
    private boolean closing;

    // Tab 1: My Available Slots
    private final DefaultTableModel mySlotsModel;
    private final JTable mySlotsTable;
    private final JButton refreshSlotsBtn;
    private List<Map<String, Object>> mySlots = new ArrayList<>();

    // Tab 2: Daily Schedule & Minutes
    private LocalDate selectedDate;
    private final JTextField dateField;
    private final DefaultTableModel daySlotsModel;
    private final JTable daySlotsTable;
    private final DefaultTableModel dayBookingsModel;
    private final JTable dayBookingsTable;
    private final JButton loadDayBtn;
    private List<Map<String, Object>> daySlots = new ArrayList<>();
    private List<DailyBookingRow> allDayBookings = new ArrayList<>();
    private List<DailyBookingRow> visibleDayBookings = new ArrayList<>();

    // Tab 3: History per Student & Minutes
    private final JComboBox<StudentOption> studentFilterBox;
    private final JTextField historySearchField;
    private final DefaultTableModel historyModel;
    private final JTable historyTable;
    private final JLabel historyDetailLabel;
    private final JTextArea historyMinutesArea;
    private final JButton saveHistoryMinutesBtn;
    private final JButton refreshHistoryBtn;
    private List<Map<String, Object>> allHistory = new ArrayList<>();
    private List<Map<String, Object>> visibleHistory = new ArrayList<>();
    private boolean updatingStudentDropdown = false;

    public TeacherFrame(
        NetworkClient client,
        String host,
        int port,
        long userId,
        String username,
        String displayName
    ) {
        super("Meeting Scheduler — Teacher (" + displayName + ")");
        this.client = client;
        this.host = host;
        this.port = port;
        this.selectedDate = LocalDate.now();

        setDefaultCloseOperation(JFrame.DISPOSE_ON_CLOSE);
        setSize(1020, 680);
        setMinimumSize(new Dimension(880, 580));
        setLocationRelativeTo(null);
        getContentPane().setBackground(UiStyle.BG_LIGHT);
        setLayout(new BorderLayout());

        // Header Bar
        JPanel header = new JPanel(new BorderLayout());
        header.setBackground(UiStyle.PRIMARY);
        header.setBorder(BorderFactory.createEmptyBorder(12, 18, 12, 18));

        JPanel titleBox = new JPanel(new BorderLayout());
        titleBox.setOpaque(false);
        JLabel title = new JLabel("Teacher Dashboard");
        title.setFont(UiStyle.FONT_TITLE);
        title.setForeground(Color.WHITE);
        JLabel userInfo = new JLabel("Signed in as: " + displayName + " (@" + username + ", ID #" + userId + ")");
        userInfo.setFont(UiStyle.FONT_SMALL);
        userInfo.setForeground(new Color(255, 225, 225));
        titleBox.add(title, BorderLayout.NORTH);
        titleBox.add(userInfo, BorderLayout.SOUTH);

        JButton logoutBtn = UiStyle.secondaryButton("Logout");
        logoutBtn.addActionListener(e -> performLogout());

        header.add(titleBox, BorderLayout.WEST);
        header.add(logoutBtn, BorderLayout.EAST);
        add(header, BorderLayout.NORTH);

        // Tabs
        JTabbedPane tabs = new JTabbedPane();
        tabs.setFont(UiStyle.FONT_BOLD);
        tabs.setBorder(BorderFactory.createEmptyBorder(10, 12, 6, 12));

        // ============================================================
        // TAB 1: MY AVAILABLE SLOTS (CREATE & EDIT)
        // ============================================================
        JPanel slotsTab = new JPanel(new BorderLayout(0, 10));
        slotsTab.setBackground(UiStyle.BG_LIGHT);
        slotsTab.setBorder(BorderFactory.createEmptyBorder(8, 6, 6, 6));

        JPanel slotsToolbar = new JPanel(new FlowLayout(FlowLayout.LEFT, 8, 4));
        slotsToolbar.setBackground(UiStyle.CARD_BG);
        slotsToolbar.setBorder(BorderFactory.createLineBorder(UiStyle.BORDER_COLOR, 1, true));

        JButton createSlotBtn = UiStyle.primaryButton("+ Declare New Slot");
        JButton editSlotBtn = UiStyle.accentButton("Edit Selected Slot");
        refreshSlotsBtn = UiStyle.secondaryButton("Refresh");

        slotsToolbar.add(createSlotBtn);
        slotsToolbar.add(editSlotBtn);
        slotsToolbar.add(refreshSlotsBtn);

        mySlotsModel = new DefaultTableModel(
            new String[]{"Slot ID", "Date & Time", "Type", "Booked / Max", "Mode Lock"}, 0
        ) {
            @Override public boolean isCellEditable(int r, int c) { return false; }
        };
        mySlotsTable = new JTable(mySlotsModel);
        UiStyle.styleTable(mySlotsTable);
        mySlotsTable.getColumnModel().getColumn(0).setPreferredWidth(70);
        mySlotsTable.getColumnModel().getColumn(1).setPreferredWidth(250);
        mySlotsTable.getColumnModel().getColumn(2).setPreferredWidth(100);
        mySlotsTable.getColumnModel().getColumn(3).setPreferredWidth(110);
        mySlotsTable.getColumnModel().getColumn(4).setPreferredWidth(160);

        JLabel slotNote = new JLabel(
            "Note: This list shows your upcoming slots with open seats. "
            + "Full or past slots are always visible in 'Daily Schedule'. Slots with active bookings cannot be edited.");
        slotNote.setFont(UiStyle.FONT_SMALL);
        slotNote.setForeground(UiStyle.TEXT_MUTED);

        slotsTab.add(slotsToolbar, BorderLayout.NORTH);
        slotsTab.add(new JScrollPane(mySlotsTable), BorderLayout.CENTER);
        slotsTab.add(slotNote, BorderLayout.SOUTH);

        tabs.addTab("Manage Available Slots", slotsTab);

        // ============================================================
        // TAB 2: DAILY SCHEDULE & MEETING MINUTES (VIEW_DAY + ADD_MINUTES)
        // ============================================================
        JPanel dayTab = new JPanel(new BorderLayout(0, 10));
        dayTab.setBackground(UiStyle.BG_LIGHT);
        dayTab.setBorder(BorderFactory.createEmptyBorder(8, 6, 6, 6));

        JPanel dayToolbar = new JPanel(new FlowLayout(FlowLayout.LEFT, 8, 4));
        dayToolbar.setBackground(UiStyle.CARD_BG);
        dayToolbar.setBorder(BorderFactory.createLineBorder(UiStyle.BORDER_COLOR, 1, true));

        JButton prevDayBtn = UiStyle.secondaryButton("< Prev Day");
        JButton todayBtn = UiStyle.secondaryButton("Today");
        JButton nextDayBtn = UiStyle.secondaryButton("Next Day >");
        dateField = UiStyle.textField(10);
        dateField.setText(Protocol.DATE_FMT.format(selectedDate));
        loadDayBtn = UiStyle.accentButton("Load Date");
        JButton editDaySlotBtn = UiStyle.secondaryButton("Edit Selected Slot");

        dayToolbar.add(prevDayBtn);
        dayToolbar.add(todayBtn);
        dayToolbar.add(nextDayBtn);
        dayToolbar.add(new JLabel("Date (YYYY-MM-DD):"));
        dayToolbar.add(dateField);
        dayToolbar.add(loadDayBtn);
        dayToolbar.add(editDaySlotBtn);

        daySlotsModel = new DefaultTableModel(
            new String[]{"Slot ID", "Time Range", "Type", "Booked / Max", "Status"}, 0
        ) {
            @Override public boolean isCellEditable(int r, int c) { return false; }
        };
        daySlotsTable = new JTable(daySlotsModel);
        UiStyle.styleTable(daySlotsTable);

        JPanel topDayPane = new JPanel(new BorderLayout(0, 4));
        topDayPane.setBackground(UiStyle.BG_LIGHT);
        JPanel topDayHeader = new JPanel(new BorderLayout());
        topDayHeader.setBackground(UiStyle.BG_LIGHT);
        JLabel topDayTitle = new JLabel("Slots on Selected Date (click a slot to filter bookings below):");
        topDayTitle.setFont(UiStyle.FONT_BOLD);
        JButton showAllBookingsBtn = UiStyle.secondaryButton("Show All Bookings on Date");
        topDayHeader.add(topDayTitle, BorderLayout.WEST);
        topDayHeader.add(showAllBookingsBtn, BorderLayout.EAST);
        topDayPane.add(topDayHeader, BorderLayout.NORTH);
        topDayPane.add(new JScrollPane(daySlotsTable), BorderLayout.CENTER);

        dayBookingsModel = new DefaultTableModel(
            new String[]{"Booking ID", "Slot ID", "Time", "Student", "Mode", "Phase", "Has Minutes", "Minutes Preview"}, 0
        ) {
            @Override public boolean isCellEditable(int r, int c) { return false; }
        };
        dayBookingsTable = new JTable(dayBookingsModel);
        UiStyle.styleTable(dayBookingsTable);
        dayBookingsTable.getColumnModel().getColumn(0).setPreferredWidth(75);
        dayBookingsTable.getColumnModel().getColumn(1).setPreferredWidth(60);
        dayBookingsTable.getColumnModel().getColumn(2).setPreferredWidth(120);
        dayBookingsTable.getColumnModel().getColumn(3).setPreferredWidth(150);
        dayBookingsTable.getColumnModel().getColumn(4).setPreferredWidth(80);
        dayBookingsTable.getColumnModel().getColumn(5).setPreferredWidth(80);
        dayBookingsTable.getColumnModel().getColumn(6).setPreferredWidth(85);
        dayBookingsTable.getColumnModel().getColumn(7).setPreferredWidth(230);

        JPanel bottomDayPane = new JPanel(new BorderLayout(0, 6));
        bottomDayPane.setBackground(UiStyle.BG_LIGHT);
        JPanel bottomDayBar = new JPanel(new BorderLayout());
        bottomDayBar.setBackground(UiStyle.BG_LIGHT);
        JLabel bookingsTitle = new JLabel("Student Bookings (select a booking to enter/edit meeting minutes):");
        bookingsTitle.setFont(UiStyle.FONT_BOLD);
        JButton enterMinutesBtn = UiStyle.primaryButton("Enter / Edit Meeting Minutes");
        bottomDayBar.add(bookingsTitle, BorderLayout.WEST);
        bottomDayBar.add(enterMinutesBtn, BorderLayout.EAST);
        bottomDayPane.add(bottomDayBar, BorderLayout.NORTH);
        bottomDayPane.add(new JScrollPane(dayBookingsTable), BorderLayout.CENTER);

        JSplitPane daySplit = new JSplitPane(JSplitPane.VERTICAL_SPLIT, topDayPane, bottomDayPane);
        daySplit.setResizeWeight(0.42);
        daySplit.setBorder(null);

        dayTab.add(dayToolbar, BorderLayout.NORTH);
        dayTab.add(daySplit, BorderLayout.CENTER);

        tabs.addTab("Daily Schedule & Minutes", dayTab);

        // ============================================================
        // TAB 3: MEETING HISTORY BY STUDENT (HISTORY + MINUTES)
        // ============================================================
        JPanel historyTab = new JPanel(new BorderLayout(0, 10));
        historyTab.setBackground(UiStyle.BG_LIGHT);
        historyTab.setBorder(BorderFactory.createEmptyBorder(8, 6, 6, 6));

        JPanel historyToolbar = new JPanel(new FlowLayout(FlowLayout.LEFT, 8, 4));
        historyToolbar.setBackground(UiStyle.CARD_BG);
        historyToolbar.setBorder(BorderFactory.createLineBorder(UiStyle.BORDER_COLOR, 1, true));

        studentFilterBox = new JComboBox<>();
        studentFilterBox.setFont(UiStyle.FONT_BODY);
        studentFilterBox.setPreferredSize(new Dimension(240, 30));
        historySearchField = UiStyle.textField(14);
        refreshHistoryBtn = UiStyle.secondaryButton("Refresh History");

        historyToolbar.add(new JLabel("Student:"));
        historyToolbar.add(studentFilterBox);
        historyToolbar.add(new JLabel("Search:"));
        historyToolbar.add(historySearchField);
        historyToolbar.add(refreshHistoryBtn);

        historyModel = new DefaultTableModel(
            new String[]{"Booking ID", "Date & Time", "Student", "Username", "Mode", "Has Minutes"}, 0
        ) {
            @Override public boolean isCellEditable(int r, int c) { return false; }
        };
        historyTable = new JTable(historyModel);
        UiStyle.styleTable(historyTable);
        historyTable.getColumnModel().getColumn(0).setPreferredWidth(80);
        historyTable.getColumnModel().getColumn(1).setPreferredWidth(230);
        historyTable.getColumnModel().getColumn(2).setPreferredWidth(180);
        historyTable.getColumnModel().getColumn(3).setPreferredWidth(130);
        historyTable.getColumnModel().getColumn(4).setPreferredWidth(85);
        historyTable.getColumnModel().getColumn(5).setPreferredWidth(95);

        JPanel minutesReaderPane = new JPanel(new BorderLayout(0, 6));
        minutesReaderPane.setBackground(UiStyle.CARD_BG);
        minutesReaderPane.setBorder(UiStyle.cardBorder("Meeting Minutes (Selected Past/Ongoing Meeting)"));

        historyDetailLabel = new JLabel("Select a meeting above to view or update its minutes.");
        historyDetailLabel.setFont(UiStyle.FONT_SMALL);
        historyDetailLabel.setForeground(UiStyle.TEXT_MUTED);

        historyMinutesArea = new JTextArea(5, 50);
        historyMinutesArea.setFont(UiStyle.FONT_BODY);
        historyMinutesArea.setLineWrap(true);
        historyMinutesArea.setWrapStyleWord(true);
        historyMinutesArea.setEnabled(false);

        saveHistoryMinutesBtn = UiStyle.primaryButton("Save Updated Minutes");
        saveHistoryMinutesBtn.setEnabled(false);
        JPanel saveMinRow = new JPanel(new FlowLayout(FlowLayout.RIGHT, 0, 2));
        saveMinRow.setBackground(UiStyle.CARD_BG);
        saveMinRow.add(saveHistoryMinutesBtn);

        minutesReaderPane.add(historyDetailLabel, BorderLayout.NORTH);
        minutesReaderPane.add(new JScrollPane(historyMinutesArea), BorderLayout.CENTER);
        minutesReaderPane.add(saveMinRow, BorderLayout.SOUTH);

        JSplitPane historySplit = new JSplitPane(
            JSplitPane.VERTICAL_SPLIT,
            new JScrollPane(historyTable),
            minutesReaderPane
        );
        historySplit.setResizeWeight(0.58);
        historySplit.setBorder(null);

        historyTab.add(historyToolbar, BorderLayout.NORTH);
        historyTab.add(historySplit, BorderLayout.CENTER);

        tabs.addTab("Meeting History (By Student)", historyTab);

        cancellations = new CancellationPanel(client, () -> tabs.setSelectedIndex(3));
        tabs.addTab("Booking Cancellations", cancellations);
        JPanel dashboard = new JPanel(new BorderLayout());
        dashboard.add(cancellations.banner(), BorderLayout.NORTH);
        dashboard.add(tabs, BorderLayout.CENTER);
        add(dashboard, BorderLayout.CENTER);

        // Status Bar
        statusLabel = new JLabel("Loading teacher dashboard...");
        add(UiStyle.createStatusBar(statusLabel, client.getEndpoint()), BorderLayout.SOUTH);

        // ============================================================
        // EVENT WIRING
        // ============================================================
        createSlotBtn.addActionListener(e -> openSlotDialog(null));
        editSlotBtn.addActionListener(e -> {
            int row = mySlotsTable.getSelectedRow();
            if (row < 0 || row >= mySlots.size()) {
                UiStyle.showError(this, "Please select a slot to edit.");
                return;
            }
            openSlotDialog(mySlots.get(row));
        });
        refreshSlotsBtn.addActionListener(e -> loadMySlots());

        prevDayBtn.addActionListener(e -> {
            selectedDate = selectedDate.minusDays(1);
            dateField.setText(Protocol.DATE_FMT.format(selectedDate));
            loadDailySchedule();
        });
        todayBtn.addActionListener(e -> {
            selectedDate = LocalDate.now();
            dateField.setText(Protocol.DATE_FMT.format(selectedDate));
            loadDailySchedule();
        });
        nextDayBtn.addActionListener(e -> {
            selectedDate = selectedDate.plusDays(1);
            dateField.setText(Protocol.DATE_FMT.format(selectedDate));
            loadDailySchedule();
        });
        loadDayBtn.addActionListener(e -> loadDayFromField());
        dateField.addActionListener(e -> loadDayFromField());
        editDaySlotBtn.addActionListener(e -> {
            int row = daySlotsTable.getSelectedRow();
            if (row < 0 || row >= daySlots.size()) {
                UiStyle.showError(this, "Please select a slot in the top table to edit.");
                return;
            }
            openSlotDialog(daySlots.get(row));
        });
        showAllBookingsBtn.addActionListener(e -> {
            daySlotsTable.clearSelection();
            renderDayBookings(-1);
        });
        daySlotsTable.getSelectionModel().addListSelectionListener(e -> {
            if (!e.getValueIsAdjusting()) {
                int row = daySlotsTable.getSelectedRow();
                if (row >= 0 && row < daySlots.size()) {
                    long slotId = JsonUtil.getLong(daySlots.get(row), "slot_id", -1);
                    renderDayBookings(slotId);
                }
            }
        });
        enterMinutesBtn.addActionListener(e -> openMinutesDialogForSelectedDayBooking());

        refreshHistoryBtn.addActionListener(e -> loadHistory());
        studentFilterBox.addActionListener(e -> {
            if (!updatingStudentDropdown) {
                applyHistoryFilters();
            }
        });
        historySearchField.getDocument().addDocumentListener(new DocumentListener() {
            @Override public void insertUpdate(DocumentEvent e) { applyHistoryFilters(); }
            @Override public void removeUpdate(DocumentEvent e) { applyHistoryFilters(); }
            @Override public void changedUpdate(DocumentEvent e) { applyHistoryFilters(); }
        });
        historyTable.getSelectionModel().addListSelectionListener(e -> {
            if (!e.getValueIsAdjusting()) {
                displaySelectedHistoryMinutes();
            }
        });
        saveHistoryMinutesBtn.addActionListener(e -> saveMinutesFromHistoryPane());

        tabs.addChangeListener(e -> {
            int idx = tabs.getSelectedIndex();
            if (idx == 0) loadMySlots();
            else if (idx == 1) loadDailySchedule();
            else if (idx == 2) loadHistory();
        });

        addWindowListener(new WindowAdapter() {
            @Override
            public void windowClosing(WindowEvent e) {
                closeWindow();
            }
        });

        // Initial Data Load
        loadMySlots();
        loadDailySchedule();
        loadHistory();
        cancellations.start();
    }

    private void handleNetworkFailure(Exception ex) {
        if (!beginClosing()) {
            return;
        }

        UiStyle.showError(this, "Lost connection to server:\n" + ex.getMessage() + "\nReturning to login screen.");
        disconnectInBackground(false, true);
    }

    // ============================================================
    // TAB 1: SLOTS LOGIC
    // ============================================================

    private void loadMySlots() {
        refreshSlotsBtn.setEnabled(false);
        statusLabel.setText("Loading your available slots...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    return client.sendRequest("LIST_SLOTS", new LinkedHashMap<>());
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                refreshSlotsBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(TeacherFrame.this, "Failed to load slots: " + resp.getErrorMessage());
                        return;
                    }
                    mySlots = JsonUtil.getObjectList(resp.data, "slots");
                    mySlotsModel.setRowCount(0);
                    for (Map<String, Object> s : mySlots) {
                        long slotId = JsonUtil.getLong(s, "slot_id", 0);
                        long start = JsonUtil.getLong(s, "start_time", 0);
                        long end = JsonUtil.getLong(s, "end_time", 0);
                        String type = JsonUtil.getString(s, "type", "");
                        int active = JsonUtil.getInt(s, "active_count", 0);
                        int maxSize = JsonUtil.getInt(s, "max_size", 0);
                        boolean locked = JsonUtil.getBoolean(s, "mode_locked", false);
                        String lockedMode = JsonUtil.getString(s, "locked_mode", null);

                        String lockText = locked && lockedMode != null ? "Locked (" + lockedMode + ")" : "Unlocked";
                        mySlotsModel.addRow(new Object[]{
                            slotId,
                            Protocol.formatRange(start, end),
                            type,
                            active + " / " + maxSize,
                            lockText
                        });
                    }
                    statusLabel.setText("Loaded " + mySlots.size() + " available slot(s).");
                } catch (Exception ex) {
                    UiStyle.showError(TeacherFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void openSlotDialog(Map<String, Object> existingSlot) {
        boolean isEdit = existingSlot != null;
        JDialog dialog = new JDialog(this, isEdit ? "Edit Available Slot" : "Declare New Available Slot", true);
        dialog.setSize(430, 320);
        dialog.setLocationRelativeTo(this);
        dialog.setLayout(new BorderLayout());

        JPanel form = new JPanel(new GridBagLayout());
        form.setBackground(UiStyle.CARD_BG);
        form.setBorder(BorderFactory.createEmptyBorder(16, 20, 12, 20));

        LocalDate defaultDate = LocalDate.now().plusDays(1);
        String defaultStart = "09:00";
        String defaultEnd = "10:00";
        String defaultType = "both";
        int defaultMax = 5;

        if (isEdit) {
            long st = JsonUtil.getLong(existingSlot, "start_time", 0);
            long en = JsonUtil.getLong(existingSlot, "end_time", 0);
            defaultDate = Protocol.parseDate(Protocol.formatDate(st));
            defaultStart = Protocol.formatTime(st);
            defaultEnd = Protocol.formatTime(en);
            defaultType = JsonUtil.getString(existingSlot, "type", "individual");
            defaultMax = Math.max(1, JsonUtil.getInt(existingSlot, "max_size", 1));
        }

        JTextField dlgDateField = UiStyle.textField(14);
        dlgDateField.setText(Protocol.DATE_FMT.format(defaultDate));
        JTextField dlgStartField = UiStyle.textField(8);
        dlgStartField.setText(defaultStart);
        JTextField dlgEndField = UiStyle.textField(8);
        dlgEndField.setText(defaultEnd);
        JComboBox<String> dlgTypeBox = new JComboBox<>(new String[]{"individual", "group", "both"});
        dlgTypeBox.setFont(UiStyle.FONT_BODY);
        dlgTypeBox.setSelectedItem(defaultType);

        SpinnerNumberModel spinnerModel = new SpinnerNumberModel(defaultMax, 1, Protocol.MAX_GROUP_SIZE, 1);
        JSpinner dlgMaxSpinner = new JSpinner(spinnerModel);
        dlgMaxSpinner.setFont(UiStyle.FONT_BODY);

        Runnable syncCapacityRule = () -> {
            String t = (String) dlgTypeBox.getSelectedItem();
            if ("individual".equals(t)) {
                spinnerModel.setMinimum(1);
                spinnerModel.setMaximum(1);
                spinnerModel.setValue(1);
                dlgMaxSpinner.setEnabled(false);
            } else {
                spinnerModel.setMinimum(2);
                spinnerModel.setMaximum(Protocol.MAX_GROUP_SIZE);
                int cur = ((Number) spinnerModel.getValue()).intValue();
                if (cur < 2) spinnerModel.setValue(5);
                dlgMaxSpinner.setEnabled(true);
            }
        };
        syncCapacityRule.run();
        dlgTypeBox.addActionListener(e -> syncCapacityRule.run());

        GridBagConstraints c = new GridBagConstraints();
        c.insets = new Insets(6, 5, 6, 5);
        c.fill = GridBagConstraints.HORIZONTAL;

        c.gridx = 0; c.gridy = 0; c.weightx = 0;
        form.add(new JLabel("Date (YYYY-MM-DD):"), c);
        c.gridx = 1; c.weightx = 1.0;
        form.add(dlgDateField, c);

        c.gridx = 0; c.gridy = 1; c.weightx = 0;
        form.add(new JLabel("Start Time (HH:MM):"), c);
        c.gridx = 1; c.weightx = 1.0;
        form.add(dlgStartField, c);

        c.gridx = 0; c.gridy = 2; c.weightx = 0;
        form.add(new JLabel("End Time (HH:MM):"), c);
        c.gridx = 1; c.weightx = 1.0;
        form.add(dlgEndField, c);

        c.gridx = 0; c.gridy = 3; c.weightx = 0;
        form.add(new JLabel("Meeting Type:"), c);
        c.gridx = 1; c.weightx = 1.0;
        form.add(dlgTypeBox, c);

        c.gridx = 0; c.gridy = 4; c.weightx = 0;
        form.add(new JLabel("Max Students:"), c);
        c.gridx = 1; c.weightx = 1.0;
        form.add(dlgMaxSpinner, c);

        JPanel btnPanel = new JPanel(new FlowLayout(FlowLayout.RIGHT, 8, 8));
        btnPanel.setBackground(UiStyle.BG_LIGHT);
        JButton cancelBtn = UiStyle.secondaryButton("Cancel");
        JButton saveBtn = UiStyle.primaryButton(isEdit ? "Save Changes" : "Create Slot");
        btnPanel.add(cancelBtn);
        btnPanel.add(saveBtn);

        cancelBtn.addActionListener(e -> dialog.dispose());
        saveBtn.addActionListener(e -> {
            LocalDate date;
            LocalTime startTime;
            LocalTime endTime;
            try {
                date = Protocol.parseDate(dlgDateField.getText());
                startTime = Protocol.parseTime(dlgStartField.getText());
                endTime = Protocol.parseTime(dlgEndField.getText());
            } catch (DateTimeParseException ex) {
                UiStyle.showError(dialog, "Invalid date or time format.\nUse YYYY-MM-DD and HH:MM (24-hour).");
                return;
            }

            long startEpoch = Protocol.toEpochSecond(date, startTime);
            long endEpoch = Protocol.toEpochSecond(date, endTime);
            if (endEpoch <= startEpoch) {
                UiStyle.showError(dialog, "End time must be after start time.");
                return;
            }

            String type = (String) dlgTypeBox.getSelectedItem();
            int maxSize = ((Number) dlgMaxSpinner.getValue()).intValue();

            saveBtn.setEnabled(false);
            new SwingWorker<NetworkClient.Response, Void>() {
                private Exception error;

                @Override
                protected NetworkClient.Response doInBackground() {
                    try {
                        Map<String, Object> data = new LinkedHashMap<>();
                        if (isEdit) {
                            data.put("slot_id", JsonUtil.getLong(existingSlot, "slot_id", 0));
                        }
                        data.put("start_time", startEpoch);
                        data.put("end_time", endEpoch);
                        data.put("type", type);
                        data.put("max_size", maxSize);
                        return client.sendRequest(isEdit ? "EDIT_SLOT" : "CREATE_SLOT", data);
                    } catch (Exception ex) {
                        error = ex;
                        return null;
                    }
                }

                @Override
                protected void done() {
                    saveBtn.setEnabled(true);
                    if (error != null) {
                        dialog.dispose();
                        handleNetworkFailure(error);
                        return;
                    }
                    try {
                        NetworkClient.Response resp = get();
                        if (resp == null) return;
                        if (!resp.isOk()) {
                            UiStyle.showError(dialog, (isEdit ? "Edit failed: " : "Create failed: ") + resp.getErrorMessage());
                            return;
                        }
                        long slotId = JsonUtil.getLong(resp.data, "slot_id", 0);
                        dialog.dispose();
                        UiStyle.showInfo(TeacherFrame.this,
                            (isEdit ? "Slot #" + slotId + " updated successfully." : "Slot #" + slotId + " created successfully."));
                        loadMySlots();
                        loadDailySchedule();
                    } catch (Exception ex) {
                        UiStyle.showError(dialog, "Error: " + ex.getMessage());
                    }
                }
            }.execute();
        });

        dialog.add(form, BorderLayout.CENTER);
        dialog.add(btnPanel, BorderLayout.SOUTH);
        dialog.setVisible(true);
    }

    // ============================================================
    // TAB 2: DAILY SCHEDULE & MINUTES LOGIC
    // ============================================================

    private void loadDayFromField() {
        try {
            selectedDate = Protocol.parseDate(dateField.getText());
            dateField.setText(Protocol.DATE_FMT.format(selectedDate));
            loadDailySchedule();
        } catch (DateTimeParseException ex) {
            UiStyle.showError(this, "Invalid date format. Please use YYYY-MM-DD.");
        }
    }

    private void loadDailySchedule() {
        long startEpoch = Protocol.startOfDayEpoch(selectedDate);
        long endEpoch = Protocol.startOfDayEpoch(selectedDate.plusDays(1));

        loadDayBtn.setEnabled(false);
        statusLabel.setText("Loading daily schedule for " + Protocol.DATE_FMT.format(selectedDate) + "...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("start_time", startEpoch);
                    data.put("end_time", endEpoch);
                    return client.sendRequest("VIEW_DAY", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                loadDayBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(TeacherFrame.this, "Failed to load daily schedule: " + resp.getErrorMessage());
                        return;
                    }

                    daySlots = JsonUtil.getObjectList(resp.data, "slots");
                    daySlotsModel.setRowCount(0);
                    allDayBookings = new ArrayList<>();

                    for (Map<String, Object> s : daySlots) {
                        long slotId = JsonUtil.getLong(s, "slot_id", 0);
                        long start = JsonUtil.getLong(s, "start_time", 0);
                        long end = JsonUtil.getLong(s, "end_time", 0);
                        String type = JsonUtil.getString(s, "type", "");
                        int active = JsonUtil.getInt(s, "active_count", 0);
                        int maxSize = JsonUtil.getInt(s, "max_size", 0);
                        String phase = Protocol.meetingPhase(start, end);

                        daySlotsModel.addRow(new Object[]{
                            slotId,
                            Protocol.formatRange(start, end),
                            type,
                            active + " / " + maxSize,
                            phase
                        });

                        List<Map<String, Object>> bookings = JsonUtil.getObjectList(s, "bookings");
                        for (Map<String, Object> b : bookings) {
                            allDayBookings.add(new DailyBookingRow(slotId, start, end, b));
                        }
                    }

                    renderDayBookings(-1);
                    statusLabel.setText("Date " + Protocol.DATE_FMT.format(selectedDate)
                        + ": " + daySlots.size() + " slot(s), " + allDayBookings.size() + " booking(s).");
                } catch (Exception ex) {
                    UiStyle.showError(TeacherFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void renderDayBookings(long filterSlotId) {
        visibleDayBookings = new ArrayList<>();
        dayBookingsModel.setRowCount(0);

        for (DailyBookingRow row : allDayBookings) {
            if (filterSlotId != -1 && row.slotId != filterSlotId) {
                continue;
            }
            Map<String, Object> b = row.booking;
            long bookingId = JsonUtil.getLong(b, "booking_id", 0);
            String studentName = JsonUtil.getString(b, "student_name", "Unknown");
            String mode = JsonUtil.getString(b, "mode", "");
            boolean hasMin = JsonUtil.getBoolean(b, "has_minutes", false);
            String minutes = JsonUtil.getString(b, "minutes", "");
            String preview = hasMin
                ? (minutes.length() > 60 ? minutes.substring(0, 60).replace('\n', ' ') + "..." : minutes.replace('\n', ' '))
                : "(none)";

            visibleDayBookings.add(row);
            dayBookingsModel.addRow(new Object[]{
                bookingId,
                row.slotId,
                Protocol.formatTime(row.startTime) + " - " + Protocol.formatTime(row.endTime),
                studentName,
                mode,
                Protocol.meetingPhase(row.startTime, row.endTime),
                hasMin ? "Yes" : "No",
                preview
            });
        }
    }

    private void openMinutesDialogForSelectedDayBooking() {
        int rowIdx = dayBookingsTable.getSelectedRow();
        if (rowIdx < 0 || rowIdx >= visibleDayBookings.size()) {
            UiStyle.showError(this, "Please select a student booking first.");
            return;
        }
        DailyBookingRow row = visibleDayBookings.get(rowIdx);
        Map<String, Object> b = row.booking;
        long bookingId = JsonUtil.getLong(b, "booking_id", 0);
        String studentName = JsonUtil.getString(b, "student_name", "Unknown");
        String existingMinutes = JsonUtil.getString(b, "minutes", "");

        JDialog dialog = new JDialog(this, "Meeting Minutes — Booking #" + bookingId, true);
        dialog.setSize(520, 380);
        dialog.setLocationRelativeTo(this);
        dialog.setLayout(new BorderLayout(0, 8));

        JPanel topInfo = new JPanel(new BorderLayout());
        topInfo.setBackground(UiStyle.BG_LIGHT);
        topInfo.setBorder(BorderFactory.createEmptyBorder(10, 14, 4, 14));
        JLabel info = new JLabel(
            "Student: " + studentName
            + "   |   Time: " + Protocol.formatRange(row.startTime, row.endTime)
            + " (" + Protocol.meetingPhase(row.startTime, row.endTime) + ")");
        info.setFont(UiStyle.FONT_BOLD);
        topInfo.add(info, BorderLayout.CENTER);

        JTextArea textArea = new JTextArea(existingMinutes);
        textArea.setFont(UiStyle.FONT_BODY);
        textArea.setLineWrap(true);
        textArea.setWrapStyleWord(true);

        JLabel counterLabel = new JLabel();
        counterLabel.setFont(UiStyle.FONT_SMALL);
        counterLabel.setForeground(UiStyle.TEXT_MUTED);
        Runnable updateCounter = () -> {
            int bytes = textArea.getText().getBytes(StandardCharsets.UTF_8).length;
            counterLabel.setText(bytes + " / " + Protocol.MINUTES_MAX + " bytes (allowed for ongoing or past meetings)");
            counterLabel.setForeground(bytes > Protocol.MINUTES_MAX ? UiStyle.DANGER : UiStyle.TEXT_MUTED);
        };
        updateCounter.run();
        textArea.getDocument().addDocumentListener(new DocumentListener() {
            @Override public void insertUpdate(DocumentEvent e) { updateCounter.run(); }
            @Override public void removeUpdate(DocumentEvent e) { updateCounter.run(); }
            @Override public void changedUpdate(DocumentEvent e) { updateCounter.run(); }
        });

        JPanel center = new JPanel(new BorderLayout(0, 6));
        center.setBorder(BorderFactory.createEmptyBorder(4, 14, 4, 14));
        center.add(new JScrollPane(textArea), BorderLayout.CENTER);
        center.add(counterLabel, BorderLayout.SOUTH);

        JPanel bottom = new JPanel(new FlowLayout(FlowLayout.RIGHT, 8, 8));
        JButton cancelBtn = UiStyle.secondaryButton("Cancel");
        JButton saveBtn = UiStyle.primaryButton("Save Minutes");
        bottom.add(cancelBtn);
        bottom.add(saveBtn);

        cancelBtn.addActionListener(e -> dialog.dispose());
        saveBtn.addActionListener(e -> {
            String content = textArea.getText().trim();
            if (content.isEmpty()) {
                UiStyle.showError(dialog, "Meeting minutes cannot be empty.");
                return;
            }
            if (content.getBytes(StandardCharsets.UTF_8).length > Protocol.MINUTES_MAX) {
                UiStyle.showError(dialog, "Meeting minutes exceed " + Protocol.MINUTES_MAX + " bytes.");
                return;
            }
            saveBtn.setEnabled(false);
            submitMinutes(bookingId, content, dialog, () -> {
                saveBtn.setEnabled(true);
                dialog.dispose();
                loadDailySchedule();
                loadHistory();
            }, () -> saveBtn.setEnabled(true));
        });

        dialog.add(topInfo, BorderLayout.NORTH);
        dialog.add(center, BorderLayout.CENTER);
        dialog.add(bottom, BorderLayout.SOUTH);
        dialog.setVisible(true);
    }

    private void submitMinutes(
        long bookingId,
        String content,
        java.awt.Component dialogParent,
        Runnable onSuccess,
        Runnable onFail
    ) {
        statusLabel.setText("Saving minutes for booking #" + bookingId + "...");
        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    Map<String, Object> data = new LinkedHashMap<>();
                    data.put("booking_id", bookingId);
                    data.put("content", content);
                    return client.sendRequest("ADD_MINUTES", data);
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                if (error != null) {
                    if (dialogParent instanceof JDialog) {
                        ((JDialog) dialogParent).dispose();
                    }
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(dialogParent, "Failed to save minutes: " + resp.getErrorMessage());
                        statusLabel.setText("Failed to save minutes.");
                        if (onFail != null) onFail.run();
                        return;
                    }
                    UiStyle.showInfo(dialogParent, "Meeting minutes saved successfully.");
                    statusLabel.setText("Saved minutes for booking #" + bookingId + ".");
                    if (onSuccess != null) onSuccess.run();
                } catch (Exception ex) {
                    UiStyle.showError(dialogParent, "Error: " + ex.getMessage());
                    if (onFail != null) onFail.run();
                }
            }
        }.execute();
    }

    // ============================================================
    // TAB 3: HISTORY BY STUDENT LOGIC
    // ============================================================

    private void loadHistory() {
        refreshHistoryBtn.setEnabled(false);
        statusLabel.setText("Loading meeting history...");

        new SwingWorker<NetworkClient.Response, Void>() {
            private Exception error;

            @Override
            protected NetworkClient.Response doInBackground() {
                try {
                    return client.sendRequest("HISTORY", new LinkedHashMap<>());
                } catch (Exception ex) {
                    error = ex;
                    return null;
                }
            }

            @Override
            protected void done() {
                refreshHistoryBtn.setEnabled(true);
                if (error != null) {
                    handleNetworkFailure(error);
                    return;
                }
                try {
                    NetworkClient.Response resp = get();
                    if (resp == null) return;
                    if (!resp.isOk()) {
                        UiStyle.showError(TeacherFrame.this, "Failed to load history: " + resp.getErrorMessage());
                        return;
                    }

                    allHistory = JsonUtil.getObjectList(resp.data, "history");
                    rebuildStudentDropdown();
                    applyHistoryFilters();
                    statusLabel.setText("Loaded " + allHistory.size() + " past/ongoing meeting(s).");
                } catch (Exception ex) {
                    UiStyle.showError(TeacherFrame.this, "Error: " + ex.getMessage());
                }
            }
        }.execute();
    }

    private void rebuildStudentDropdown() {
        StudentOption previouslySelected = (StudentOption) studentFilterBox.getSelectedItem();
        String prevUsername = previouslySelected != null ? previouslySelected.username : null;

        Map<String, String> uniqueStudents = new LinkedHashMap<>();
        for (Map<String, Object> item : allHistory) {
            String uname = JsonUtil.getString(item, "student_username", "");
            String sname = JsonUtil.getString(item, "student_name", uname);
            if (!uname.isEmpty() && !uniqueStudents.containsKey(uname)) {
                uniqueStudents.put(uname, sname + " (@" + uname + ")");
            }
        }

        updatingStudentDropdown = true;
        studentFilterBox.removeAllItems();
        studentFilterBox.addItem(new StudentOption(null, "All Students (" + uniqueStudents.size() + ")"));

        int selectIndex = 0;
        int idx = 1;
        for (Map.Entry<String, String> entry : uniqueStudents.entrySet()) {
            studentFilterBox.addItem(new StudentOption(entry.getKey(), entry.getValue()));
            if (entry.getKey().equals(prevUsername)) {
                selectIndex = idx;
            }
            idx++;
        }
        studentFilterBox.setSelectedIndex(selectIndex);
        updatingStudentDropdown = false;
    }

    private void applyHistoryFilters() {
        StudentOption selected = (StudentOption) studentFilterBox.getSelectedItem();
        String selectedUsername = selected != null ? selected.username : null;
        String search = historySearchField.getText().trim().toLowerCase();

        visibleHistory = new ArrayList<>();
        historyModel.setRowCount(0);

        for (Map<String, Object> item : allHistory) {
            String uname = JsonUtil.getString(item, "student_username", "");
            String sname = JsonUtil.getString(item, "student_name", "");
            String minutes = JsonUtil.getString(item, "minutes", "");

            if (selectedUsername != null && !selectedUsername.equals(uname)) {
                continue;
            }
            if (!search.isEmpty()
                && !sname.toLowerCase().contains(search)
                && !uname.toLowerCase().contains(search)
                && !minutes.toLowerCase().contains(search)) {
                continue;
            }

            long bookingId = JsonUtil.getLong(item, "booking_id", 0);
            long start = JsonUtil.getLong(item, "start_time", 0);
            long end = JsonUtil.getLong(item, "end_time", 0);
            String mode = JsonUtil.getString(item, "mode", "");
            boolean hasMin = JsonUtil.getBoolean(item, "has_minutes", false);

            visibleHistory.add(item);
            historyModel.addRow(new Object[]{
                bookingId,
                Protocol.formatRange(start, end),
                sname,
                uname,
                mode,
                hasMin ? "Yes" : "No"
            });
        }

        if (visibleHistory.isEmpty()) {
            historyDetailLabel.setText("No matching meetings found.");
            historyMinutesArea.setText("");
            historyMinutesArea.setEnabled(false);
            saveHistoryMinutesBtn.setEnabled(false);
        } else {
            historyTable.setRowSelectionInterval(0, 0);
            displaySelectedHistoryMinutes();
        }
    }

    private void displaySelectedHistoryMinutes() {
        int row = historyTable.getSelectedRow();
        if (row < 0 || row >= visibleHistory.size()) {
            historyDetailLabel.setText("Select a meeting above to view or update its minutes.");
            historyMinutesArea.setText("");
            historyMinutesArea.setEnabled(false);
            saveHistoryMinutesBtn.setEnabled(false);
            return;
        }
        Map<String, Object> item = visibleHistory.get(row);
        long bookingId = JsonUtil.getLong(item, "booking_id", 0);
        String sname = JsonUtil.getString(item, "student_name", "");
        String uname = JsonUtil.getString(item, "student_username", "");
        long start = JsonUtil.getLong(item, "start_time", 0);
        long end = JsonUtil.getLong(item, "end_time", 0);
        boolean hasMin = JsonUtil.getBoolean(item, "has_minutes", false);
        String minutes = JsonUtil.getString(item, "minutes", "");
        long updatedAt = JsonUtil.getLong(item, "minutes_updated_at", 0);

        String meta = "Booking #" + bookingId + " | " + sname + " (@" + uname + ") | "
            + Protocol.formatRange(start, end)
            + (hasMin ? " | Updated: " + Protocol.formatTimestamp(updatedAt) : " | No minutes recorded yet");
        historyDetailLabel.setText(meta);
        historyMinutesArea.setText(minutes);
        historyMinutesArea.setCaretPosition(0);
        historyMinutesArea.setEnabled(true);
        saveHistoryMinutesBtn.setEnabled(true);
    }

    private void saveMinutesFromHistoryPane() {
        int row = historyTable.getSelectedRow();
        if (row < 0 || row >= visibleHistory.size()) return;

        Map<String, Object> item = visibleHistory.get(row);
        long bookingId = JsonUtil.getLong(item, "booking_id", 0);
        String content = historyMinutesArea.getText().trim();

        if (content.isEmpty()) {
            UiStyle.showError(this, "Meeting minutes cannot be empty.");
            return;
        }
        if (content.getBytes(StandardCharsets.UTF_8).length > Protocol.MINUTES_MAX) {
            UiStyle.showError(this, "Meeting minutes exceed " + Protocol.MINUTES_MAX + " bytes.");
            return;
        }

        saveHistoryMinutesBtn.setEnabled(false);
        submitMinutes(bookingId, content, this, () -> {
            saveHistoryMinutesBtn.setEnabled(true);
            loadHistory();
            loadDailySchedule();
        }, () -> saveHistoryMinutesBtn.setEnabled(true));
    }

    private boolean beginClosing() {
        if (closing) {
            return false;
        }

        closing = true;
        cancellations.stop();
        return true;
    }

    private void closeWindow() {
        if (beginClosing()) {
            disconnectInBackground(false, false);
        }
    }

    private void performLogout() {
        if (!beginClosing()) {
            return;
        }

        statusLabel.setText("Logging out...");
        disconnectInBackground(true, true);
    }

    private void disconnectInBackground(boolean logout, boolean returnToLogin) {
        new SwingWorker<Void, Void>() {
            @Override
            protected Void doInBackground() {
                try {
                    if (logout) {
                        client.sendRequest("LOGOUT", Map.of());
                    }
                } catch (Exception ignored) {
                } finally {
                    client.disconnect();
                }
                return null;
            }

            @Override
            protected void done() {
                if (returnToLogin && isDisplayable()) {
                    dispose();
                    new LoginFrame(host, port).setVisible(true);
                }
            }
        }.execute();
    }
}
