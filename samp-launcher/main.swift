import Cocoa
import Foundation

// MARK: - Models

struct FavoriteEntry: Codable, Equatable {
    var host: String
    var port: UInt16
    var password: String
    var address: String { "\(host):\(port)" }
}

struct LauncherConfig: Codable {
    var nickname: String = "MacPlayer"
    var dataPath: String = "/Users/lakomoor/ported/gtasa/GTA_SA_1.0"
    var windowed: Bool = true
    var favorites: [FavoriteEntry] = []
}

struct OpenMpServerDTO: Decodable {
    let ip: String
    let hn: String?
    let pc: Int?
    let pm: Int?
    let gm: String?
    let la: String?
    let pa: Bool?
    let vn: String?
}

final class ServerRow {
    var host: String
    var port: UInt16
    var hostname: String
    var players: Int
    var maxPlayers: Int
    var ping: Int  // -1 = unknown / offline
    var gamemode: String
    var language: String
    var passworded: Bool
    var savedPassword: String
    var version: String

    var address: String { "\(host):\(port)" }
    var playersText: String { maxPlayers > 0 ? "\(players) / \(maxPlayers)" : "- / -" }
    var pingText: String { ping >= 0 ? "\(ping)" : "-" }

    init(host: String, port: UInt16, hostname: String = "", players: Int = 0, maxPlayers: Int = 0,
         ping: Int = -1, gamemode: String = "", language: String = "", passworded: Bool = false,
         savedPassword: String = "", version: String = "0.3.7") {
        self.host = host
        self.port = port
        self.hostname = hostname.isEmpty ? "(Retrieving info...) \(host):\(port)" : hostname
        self.players = players
        self.maxPlayers = maxPlayers
        self.ping = ping
        self.gamemode = gamemode
        self.language = language
        self.passworded = passworded
        self.savedPassword = savedPassword
        self.version = version
    }
}

// MARK: - SA-MP UDP Query Protocol (SAMP + 4-byte IP + 2-byte port + 'i')

enum SampQuery {
    static func decodeCp1251OrUtf8(_ data: Data) -> String {
        if let utf8 = String(data: data, encoding: .utf8) {
            return utf8
        }
        let cp1251 = String.Encoding(rawValue: CFStringConvertEncodingToNSStringEncoding(
            CFStringEncoding(CFStringEncodings.windowsCyrillic.rawValue)))
        return String(data: data, encoding: cp1251) ?? String(decoding: data, as: UTF8.self)
    }

    static func resolveIPv4(_ host: String) -> UInt32? {
        var addr = in_addr()
        if inet_pton(AF_INET, host, &addr) == 1 {
            return addr.s_addr  // network byte order
        }
        var hints = addrinfo()
        hints.ai_family = AF_INET
        hints.ai_socktype = SOCK_DGRAM
        var res: UnsafeMutablePointer<addrinfo>?
        guard getaddrinfo(host, nil, &hints, &res) == 0, let first = res else {
            return nil
        }
        defer { freeaddrinfo(res) }
        let sockIn = first.pointee.ai_addr.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee }
        return sockIn.sin_addr.s_addr
    }

    struct InfoResult {
        var passworded: Bool
        var players: Int
        var maxPlayers: Int
        var hostname: String
        var gamemode: String
        var language: String
        var pingMs: Int
    }

    static func queryInfo(host: String, port: UInt16, timeoutMs: Int = 1200) -> InfoResult? {
        guard let ipNet = resolveIPv4(host) else { return nil }
        let fd = socket(AF_INET, SOCK_DGRAM, 0)
        guard fd >= 0 else { return nil }
        defer { close(fd) }

        var tv = timeval(tv_sec: timeoutMs / 1000, tv_usec: Int32((timeoutMs % 1000) * 1000))
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, socklen_t(MemoryLayout<timeval>.size))

        var sin = sockaddr_in()
        sin.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        sin.sin_family = sa_family_t(AF_INET)
        sin.sin_port = port.bigEndian
        sin.sin_addr.s_addr = ipNet

        var pkt = [UInt8](repeating: 0, count: 11)
        pkt[0] = 0x53; pkt[1] = 0x41; pkt[2] = 0x4D; pkt[3] = 0x50  // "SAMP"
        let ipHost = UInt32(bigEndian: ipNet)
        pkt[4] = UInt8((ipHost >> 24) & 0xFF)
        pkt[5] = UInt8((ipHost >> 16) & 0xFF)
        pkt[6] = UInt8((ipHost >> 8) & 0xFF)
        pkt[7] = UInt8(ipHost & 0xFF)
        pkt[8] = UInt8(port & 0xFF)
        pkt[9] = UInt8((port >> 8) & 0xFF)
        pkt[10] = 0x69  // 'i'

        let t0 = DispatchTime.now().uptimeNanoseconds
        let sent = withUnsafePointer(to: &sin) { ptr in
            ptr.withMemoryRebound(to: sockaddr.self, capacity: 1) { sa in
                sendto(fd, pkt, pkt.count, 0, sa, socklen_t(MemoryLayout<sockaddr_in>.size))
            }
        }
        guard sent == pkt.count else { return nil }

        var buf = [UInt8](repeating: 0, count: 2048)
        let n = recv(fd, &buf, buf.count, 0)
        let t1 = DispatchTime.now().uptimeNanoseconds
        guard n > 11 else { return nil }
        guard buf[0] == 0x53, buf[1] == 0x41, buf[2] == 0x4D, buf[3] == 0x50, buf[10] == 0x69 else {
            return nil
        }

        let pingMs = max(1, Int((t1 - t0) / 1_000_000))
        var off = 11
        guard off + 5 <= n else { return nil }
        let passworded = buf[off] != 0; off += 1
        let players = Int(buf[off]) | (Int(buf[off + 1]) << 8); off += 2
        let maxPlayers = Int(buf[off]) | (Int(buf[off + 1]) << 8); off += 2

        func readLStr() -> String {
            guard off + 4 <= n else { return "" }
            let len = Int(buf[off]) | (Int(buf[off + 1]) << 8) | (Int(buf[off + 2]) << 16) | (Int(buf[off + 3]) << 24)
            off += 4
            guard len >= 0, off + len <= n else { return "" }
            let slice = Data(buf[off..<(off + len)])
            off += len
            return decodeCp1251OrUtf8(slice)
        }

        let hn = readLStr()
        let gm = readLStr()
        let la = readLStr()
        return InfoResult(passworded: passworded, players: players, maxPlayers: maxPlayers,
                          hostname: hn, gamemode: gm, language: la, pingMs: pingMs)
    }
}

// MARK: - Main Launcher Window Controller

final class SampLauncherController: NSObject, NSApplicationDelegate, NSTableViewDataSource, NSTableViewDelegate {
    var window: NSWindow!
    var nameField: NSTextField!
    var searchField: NSSearchField!
    var windowedCheck: NSButton!
    var tabControl: NSSegmentedControl!
    var tableView: NSTableView!
    var statusLabel: NSTextField!
    var passwordField: NSSecureTextField!
    var dataPathLabel: NSTextField!

    var config = LauncherConfig()
    var favoriteRows: [ServerRow] = []
    var internetRows: [ServerRow] = []
    var displayedRows: [ServerRow] = []

    var showingInternet: Bool { tabControl.selectedSegment == 1 }
    let queryQueue = DispatchQueue(label: "samp.query", qos: .userInitiated, attributes: .concurrent)
    var gameProcess: Process?

    var configURL: URL {
        let appSup = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first!
        let dir = appSup.appendingPathComponent("gtasa-pc", isDirectory: true)
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        return dir.appendingPathComponent("samp_launcher.json")
    }

    var gtasaBinaryPath: String {
        let bundleDir = Bundle.main.bundleURL.deletingLastPathComponent()
        let candidate = bundleDir.appendingPathComponent("sa_modern/build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc").path
        if FileManager.default.isExecutableFile(atPath: candidate) {
            return candidate
        }
        return "/Users/lakomoor/ported/gtasa/sa_modern/build/macos/gtasa-pc.app/Contents/MacOS/gtasa-pc"
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        loadConfig()
        buildUI()
        rebuildFavoritesFromConfig()
        applyFilterAndReload()
        refreshFavorites()
        fetchInternetServers()
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        return true
    }

    func loadConfig() {
        if let data = try? Data(contentsOf: configURL),
           let decoded = try? JSONDecoder().decode(LauncherConfig.self, from: data) {
            config = decoded
        }
        if config.favorites.isEmpty {
            config.favorites = [
                FavoriteEntry(host: "127.0.0.1", port: 7777, password: "")
            ]
        }
    }

    func saveConfig() {
        config.nickname = nameField.stringValue.trimmingCharacters(in: .whitespacesAndNewlines)
        if config.nickname.isEmpty { config.nickname = "MacPlayer" }
        config.windowed = (windowedCheck.state == .on)
        if let data = try? JSONEncoder().encode(config) {
            try? data.write(to: configURL)
        }
    }

    func buildUI() {
        let rect = NSRect(x: 0, y: 0, width: 1020, height: 640)
        window = NSWindow(contentRect: rect,
                          styleMask: [.titled, .closable, .miniaturizable, .resizable],
                          backing: .buffered,
                          defer: false)
        window.title = "SA-MP 0.3.7 — macOS Client (sa_modern)"
        window.minSize = NSSize(width: 820, height: 500)
        window.center()

        let content = NSView(frame: rect)
        content.autoresizingMask = [.width, .height]
        window.contentView = content

        // Top bar
        let topBar = NSStackView()
        topBar.orientation = .horizontal
        topBar.spacing = 8
        topBar.alignment = .centerY
        topBar.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(topBar)

        let connectBtn = NSButton(title: "▶ Connect", target: self, action: #selector(connectSelected))
        connectBtn.bezelStyle = .rounded
        connectBtn.keyEquivalent = "\r"

        let addBtn = NSButton(title: "+ Add Server", target: self, action: #selector(addServerPrompt))
        addBtn.bezelStyle = .rounded

        let removeBtn = NSButton(title: "− Remove", target: self, action: #selector(removeSelectedFavorite))
        removeBtn.bezelStyle = .rounded

        let refreshBtn = NSButton(title: "↻ Refresh", target: self, action: #selector(refreshActiveTab))
        refreshBtn.bezelStyle = .rounded

        let nameLabel = NSTextField(labelWithString: "Name:")
        nameField = NSTextField(string: config.nickname)
        nameField.placeholderString = "Nickname"
        nameField.widthAnchor.constraint(equalToConstant: 140).isActive = true
        nameField.target = self
        nameField.action = #selector(nicknameChanged)

        windowedCheck = NSButton(checkboxWithTitle: "Windowed", target: self, action: #selector(windowedToggled))
        windowedCheck.state = config.windowed ? .on : .off

        searchField = NSSearchField()
        searchField.placeholderString = "Filter servers..."
        searchField.widthAnchor.constraint(greaterThanOrEqualToConstant: 170).isActive = true
        searchField.target = self
        searchField.action = #selector(searchChanged)

        for v in [connectBtn, addBtn, removeBtn, refreshBtn, nameLabel, nameField, windowedCheck, searchField] as [NSView] {
            topBar.addArrangedSubview(v)
        }

        // Tabs
        tabControl = NSSegmentedControl(labels: ["Favorites", "Internet (open.mp)"],
                                        trackingMode: .selectOne,
                                        target: self,
                                        action: #selector(tabChanged))
        tabControl.selectedSegment = 1  // Start on live Internet list so user immediately sees servers!
        tabControl.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(tabControl)

        // TableView
        let scroll = NSScrollView()
        scroll.hasVerticalScroller = true
        scroll.hasHorizontalScroller = true
        scroll.borderType = .bezelBorder
        scroll.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(scroll)

        tableView = NSTableView()
        tableView.usesAlternatingRowBackgroundColors = true
        tableView.allowsColumnReordering = true
        tableView.allowsMultipleSelection = false
        tableView.rowHeight = 22
        tableView.dataSource = self
        tableView.delegate = self
        tableView.target = self
        tableView.doubleAction = #selector(connectSelected)

        let columns: [(String, String, CGFloat)] = [
            ("lock", "🔒", 26),
            ("hostname", "HostName", 340),
            ("players", "Players", 82),
            ("ping", "Ping", 56),
            ("mode", "Mode", 190),
            ("lang", "Language", 110),
            ("ip", "Address", 170),
        ]
        for (id, title, width) in columns {
            let col = NSTableColumn(identifier: NSUserInterfaceItemIdentifier(id))
            col.title = title
            col.width = width
            col.minWidth = 24
            tableView.addTableColumn(col)
        }

        // Context menu
        let menu = NSMenu()
        menu.addItem(NSMenuItem(title: "Connect", action: #selector(connectSelected), keyEquivalent: ""))
        menu.addItem(NSMenuItem(title: "Add to Favorites", action: #selector(addSelectedToFavorites), keyEquivalent: ""))
        menu.addItem(NSMenuItem(title: "Copy IP:Port", action: #selector(copySelectedAddress), keyEquivalent: ""))
        menu.addItem(NSMenuItem.separator())
        menu.addItem(NSMenuItem(title: "Remove from Favorites", action: #selector(removeSelectedFavorite), keyEquivalent: ""))
        tableView.menu = menu

        scroll.documentView = tableView

        // Bottom bar
        let bottomBar = NSStackView()
        bottomBar.orientation = .horizontal
        bottomBar.spacing = 10
        bottomBar.alignment = .centerY
        bottomBar.translatesAutoresizingMaskIntoConstraints = false
        content.addSubview(bottomBar)

        let pwLabel = NSTextField(labelWithString: "Server Password:")
        passwordField = NSSecureTextField()
        passwordField.placeholderString = "(optional)"
        passwordField.widthAnchor.constraint(equalToConstant: 140).isActive = true

        let dataBtn = NSButton(title: "GTA Folder...", target: self, action: #selector(chooseGtaFolder))
        dataBtn.bezelStyle = .rounded

        dataPathLabel = NSTextField(labelWithString: config.dataPath)
        dataPathLabel.lineBreakMode = .byTruncatingMiddle
        dataPathLabel.textColor = .secondaryLabelColor
        dataPathLabel.font = NSFont.systemFont(ofSize: 11)

        statusLabel = NSTextField(labelWithString: "Loading servers...")
        statusLabel.alignment = .right
        statusLabel.font = NSFont.systemFont(ofSize: 11)
        statusLabel.textColor = .secondaryLabelColor

        for v in [pwLabel, passwordField, dataBtn, dataPathLabel, statusLabel] as [NSView] {
            bottomBar.addArrangedSubview(v)
        }

        NSLayoutConstraint.activate([
            topBar.topAnchor.constraint(equalTo: content.topAnchor, constant: 12),
            topBar.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 14),
            topBar.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -14),

            tabControl.topAnchor.constraint(equalTo: topBar.bottomAnchor, constant: 10),
            tabControl.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 14),

            scroll.topAnchor.constraint(equalTo: tabControl.bottomAnchor, constant: 8),
            scroll.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 14),
            scroll.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -14),
            scroll.bottomAnchor.constraint(equalTo: bottomBar.topAnchor, constant: -10),

            bottomBar.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 14),
            bottomBar.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -14),
            bottomBar.bottomAnchor.constraint(equalTo: content.bottomAnchor, constant: -12),
        ])

        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)
    }

    func rebuildFavoritesFromConfig() {
        favoriteRows = config.favorites.map {
            ServerRow(host: $0.host, port: $0.port, savedPassword: $0.password)
        }
    }

    func applyFilterAndReload() {
        let source = showingInternet ? internetRows : favoriteRows
        let q = searchField.stringValue.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        if q.isEmpty {
            displayedRows = source
        } else {
            displayedRows = source.filter {
                $0.hostname.lowercased().contains(q) ||
                $0.gamemode.lowercased().contains(q) ||
                $0.language.lowercased().contains(q) ||
                $0.address.lowercased().contains(q)
            }
        }
        tableView.reloadData()
        let totalPlayers = displayedRows.reduce(0) { $0 + $1.players }
        statusLabel.stringValue = "\(displayedRows.count) servers • \(totalPlayers) players online"
    }

    func refreshFavorites() {
        for row in favoriteRows {
            let h = row.host
            let p = row.port
            queryQueue.async { [weak self] in
                let info = SampQuery.queryInfo(host: h, port: p)
                DispatchQueue.main.async {
                    guard let self else { return }
                    if let info {
                        row.hostname = info.hostname
                        row.players = info.players
                        row.maxPlayers = info.maxPlayers
                        row.gamemode = info.gamemode
                        row.language = info.language
                        row.passworded = info.passworded
                        row.ping = info.pingMs
                    } else {
                        row.hostname = "(Offline) \(h):\(p)"
                        row.ping = -1
                    }
                    if !self.showingInternet {
                        self.applyFilterAndReload()
                    }
                }
            }
        }
    }

    func fetchInternetServers() {
        statusLabel.stringValue = "Fetching open.mp / SA-MP server list..."
        guard let url = URL(string: "https://api.open.mp/servers") else { return }
        URLSession.shared.dataTask(with: url) { [weak self] data, _, err in
            DispatchQueue.main.async {
                guard let self else { return }
                guard let data, err == nil,
                      let list = try? JSONDecoder().decode([OpenMpServerDTO].self, from: data) else {
                    self.statusLabel.stringValue = "Could not load Internet server list."
                    return
                }
                var rows: [ServerRow] = []
                rows.reserveCapacity(list.count)
                for item in list {
                    let parts = item.ip.split(separator: ":")
                    guard let h = parts.first else { continue }
                    let p = parts.count > 1 ? (UInt16(parts[1]) ?? 7777) : 7777
                    rows.append(ServerRow(
                        host: String(h),
                        port: p,
                        hostname: item.hn ?? item.ip,
                        players: item.pc ?? 0,
                        maxPlayers: item.pm ?? 0,
                        ping: -1,
                        gamemode: item.gm ?? "",
                        language: item.la ?? "",
                        passworded: item.pa ?? false,
                        version: item.vn ?? "0.3.7"
                    ))
                }
                rows.sort { $0.players > $1.players }
                self.internetRows = rows
                self.applyFilterAndReload()
                // Ping top 30 visible servers automatically
                for row in rows.prefix(30) {
                    let h = row.host, p = row.port
                    self.queryQueue.async { [weak self] in
                        if let info = SampQuery.queryInfo(host: h, port: p, timeoutMs: 800) {
                            DispatchQueue.main.async {
                                row.ping = info.pingMs
                                row.players = info.players
                                self?.tableView.reloadData()
                            }
                        }
                    }
                }
            }
        }.resume()
    }

    // MARK: - Actions

    @objc func tabChanged() { applyFilterAndReload() }
    @objc func searchChanged() { applyFilterAndReload() }
    @objc func nicknameChanged() { saveConfig() }
    @objc func windowedToggled() { saveConfig() }

    @objc func refreshActiveTab() {
        if showingInternet {
            fetchInternetServers()
        } else {
            refreshFavorites()
        }
    }

    @objc func addServerPrompt() {
        let alert = NSAlert()
        alert.messageText = "Add Server to Favorites"
        alert.informativeText = "Enter server address (IP:Port or hostname:Port):"
        alert.addButton(withTitle: "Add")
        alert.addButton(withTitle: "Cancel")

        let input = NSTextField(frame: NSRect(x: 0, y: 0, width: 280, height: 24))
        input.placeholderString = "127.0.0.1:7777"
        alert.accessoryView = input

        if alert.runModal() == .alertFirstButtonReturn {
            let raw = input.stringValue.trimmingCharacters(in: .whitespacesAndNewlines)
            guard !raw.isEmpty else { return }
            let parts = raw.split(separator: ":")
            let host = String(parts[0])
            let port: UInt16 = parts.count > 1 ? (UInt16(parts[1]) ?? 7777) : 7777
            let fav = FavoriteEntry(host: host, port: port, password: "")
            if !config.favorites.contains(fav) {
                config.favorites.append(fav)
                saveConfig()
                rebuildFavoritesFromConfig()
                tabControl.selectedSegment = 0
                applyFilterAndReload()
                refreshFavorites()
            }
        }
    }

    @objc func addSelectedToFavorites() {
        let idx = tableView.selectedRow
        guard idx >= 0, idx < displayedRows.count else { return }
        let row = displayedRows[idx]
        let fav = FavoriteEntry(host: row.host, port: row.port, password: "")
        if !config.favorites.contains(fav) {
            config.favorites.append(fav)
            saveConfig()
            rebuildFavoritesFromConfig()
            statusLabel.stringValue = "Added \(row.address) to Favorites."
        }
    }

    @objc func removeSelectedFavorite() {
        guard !showingInternet else { return }
        let idx = tableView.selectedRow
        guard idx >= 0, idx < displayedRows.count else { return }
        let addr = displayedRows[idx].address
        config.favorites.removeAll { $0.address == addr }
        saveConfig()
        rebuildFavoritesFromConfig()
        applyFilterAndReload()
    }

    @objc func copySelectedAddress() {
        let idx = tableView.selectedRow
        guard idx >= 0, idx < displayedRows.count else { return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(displayedRows[idx].address, forType: .string)
    }

    @objc func chooseGtaFolder() {
        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = false
        panel.message = "Select your GTA: San Andreas 1.0 folder"
        if panel.runModal() == .OK, let url = panel.url {
            config.dataPath = url.path
            dataPathLabel.stringValue = config.dataPath
            saveConfig()
        }
    }

    @objc func connectSelected() {
        let idx = tableView.selectedRow
        guard idx >= 0, idx < displayedRows.count else {
            NSSound.beep()
            return
        }
        saveConfig()
        let row = displayedRows[idx]
        let bin = gtasaBinaryPath
        guard FileManager.default.isExecutableFile(atPath: bin) else {
            let alert = NSAlert()
            alert.messageText = "gtasa-pc.app not found"
            alert.informativeText = "Expected binary at: \(bin)"
            alert.runModal()
            return
        }

        let proc = Process()
        proc.executableURL = URL(fileURLWithPath: bin)
        var args = [
            "--data", config.dataPath,
            "--samp-host", row.host,
            "--samp-port", "\(row.port)",
            "--samp-name", config.nickname,
        ]
        let pw = passwordField.stringValue.isEmpty ? row.savedPassword : passwordField.stringValue
        if !pw.isEmpty {
            args.append(contentsOf: ["--samp-password", pw])
        }
        proc.arguments = args

        var env = ProcessInfo.processInfo.environment
        if config.windowed {
            env["GTASA_PORT_WINDOWED"] = "1"
        } else {
            env.removeValue(forKey: "GTASA_PORT_WINDOWED")
        }
        proc.environment = env

        do {
            try proc.run()
            gameProcess = proc
            statusLabel.stringValue = "Launched SA-MP → \(row.address) as \(config.nickname)"
        } catch {
            let alert = NSAlert()
            alert.messageText = "Failed to launch GTA:SA"
            alert.informativeText = error.localizedDescription
            alert.runModal()
        }
    }

    // MARK: - NSTableViewDataSource / Delegate

    func numberOfRows(in tableView: NSTableView) -> Int {
        return displayedRows.count
    }

    func tableView(_ tableView: NSTableView, viewFor tableColumn: NSTableColumn?, row: Int) -> NSView? {
        guard row < displayedRows.count, let colId = tableColumn?.identifier.rawValue else { return nil }
        let item = displayedRows[row]
        let cellId = NSUserInterfaceItemIdentifier("cell_\(colId)")
        let textField: NSTextField
        if let existing = tableView.makeView(withIdentifier: cellId, owner: self) as? NSTextField {
            textField = existing
        } else {
            textField = NSTextField(labelWithString: "")
            textField.identifier = cellId
            textField.lineBreakMode = .byTruncatingTail
            textField.font = NSFont.systemFont(ofSize: 12)
        }

        switch colId {
        case "lock": textField.stringValue = item.passworded ? "🔒" : ""
        case "hostname": textField.stringValue = item.hostname
        case "players": textField.stringValue = item.playersText
        case "ping": textField.stringValue = item.pingText
        case "mode": textField.stringValue = item.gamemode
        case "lang": textField.stringValue = item.language
        case "ip": textField.stringValue = item.address
        default: textField.stringValue = ""
        }
        return textField
    }

    func tableViewSelectionDidChange(_ notification: Notification) {
        let idx = tableView.selectedRow
        guard idx >= 0, idx < displayedRows.count else { return }
        let row = displayedRows[idx]
        if row.ping < 0 {
            let h = row.host, p = row.port
            queryQueue.async { [weak self] in
                if let info = SampQuery.queryInfo(host: h, port: p, timeoutMs: 1000) {
                    DispatchQueue.main.async {
                        row.ping = info.pingMs
                        row.players = info.players
                        row.maxPlayers = info.maxPlayers
                        self?.tableView.reloadData(forRowIndexes: IndexSet(integer: idx),
                                                   columnIndexes: IndexSet(integersIn: 0..<(self?.tableView.numberOfColumns ?? 1)))
                    }
                }
            }
        }
    }
}

// MARK: - Entry Point

let app = NSApplication.shared
app.setActivationPolicy(.regular)
let delegate = SampLauncherController()
app.delegate = delegate
app.run()
