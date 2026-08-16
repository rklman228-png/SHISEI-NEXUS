import SwiftUI
import Foundation

enum MaterialType: String, CaseIterable, Codable, Identifiable {
    case alloy = "Сплав"
    case circuit = "Плата"
    case polymer = "Полимер"
    case optics = "Оптика"
    case coil = "Катушка"
    case cable = "Кабель"

    var id: String { rawValue }

    var symbol: String {
        switch self {
        case .alloy: return "hexagon.fill"
        case .circuit: return "cpu.fill"
        case .polymer: return "square.3.layers.3d"
        case .optics: return "circle.hexagongrid.fill"
        case .coil: return "hurricane"
        case .cable: return "cable.connector"
        }
    }

    var unitPrice: Int {
        switch self {
        case .alloy: return 7
        case .circuit: return 11
        case .polymer: return 5
        case .optics: return 14
        case .coil: return 9
        case .cable: return 6
        }
    }
}

enum DeviceKind: String, CaseIterable, Codable, Identifiable {
    case relay7 = "relay7"
    case courier = "courier"
    case ghostDial = "ghostDial"
    case nightglass = "nightglass"
    case patchbox = "patchbox"
    case coldcell = "coldcell"

    var id: String { rawValue }

    var title: String {
        switch self {
        case .relay7: return "RELAY-7"
        case .courier: return "COURIER / 2"
        case .ghostDial: return "GHOST DIAL"
        case .nightglass: return "NIGHTGLASS"
        case .patchbox: return "PATCHBOX N4"
        case .coldcell: return "COLDCELL"
        }
    }

    var subtitle: String {
        switch self {
        case .relay7: return "Компактный релейный модуль"
        case .courier: return "Автономный курьерский маяк"
        case .ghostDial: return "Аналоговый контрольный блок"
        case .nightglass: return "Оптический диагностический модуль"
        case .patchbox: return "Полевой коммутационный узел"
        case .coldcell: return "Стабилизированный энергоблок"
        }
    }

    var requirements: [MaterialType: Int] {
        switch self {
        case .relay7:
            return [.alloy: 2, .circuit: 1, .cable: 1]
        case .courier:
            return [.polymer: 2, .circuit: 2, .coil: 1, .cable: 1]
        case .ghostDial:
            return [.alloy: 2, .circuit: 2, .coil: 2, .optics: 1]
        case .nightglass:
            return [.polymer: 2, .optics: 2, .circuit: 2, .cable: 1]
        case .patchbox:
            return [.alloy: 3, .circuit: 2, .cable: 3]
        case .coldcell:
            return [.alloy: 3, .coil: 3, .polymer: 2, .cable: 1]
        }
    }

    var requiredBench: Int {
        switch self {
        case .relay7, .courier: return 1
        case .ghostDial, .patchbox: return 2
        case .nightglass, .coldcell: return 3
        }
    }

    var buildMinutes: Int {
        switch self {
        case .relay7: return 3
        case .courier: return 4
        case .ghostDial: return 5
        case .nightglass: return 6
        case .patchbox: return 5
        case .coldcell: return 6
        }
    }

    var baseValue: Int {
        switch self {
        case .relay7: return 62
        case .courier: return 94
        case .ghostDial: return 138
        case .nightglass: return 176
        case .patchbox: return 154
        case .coldcell: return 198
        }
    }
}

struct Order: Identifiable, Codable, Equatable {
    let id: Int
    let client: String
    let device: DeviceKind
    let reward: Int
    let urgent: Bool
    let note: String
}

enum GameSection: String, CaseIterable, Identifiable {
    case workshop = "Мастерская"
    case orders = "Заказы"
    case market = "Рынок"
    case locker = "Шкаф"

    var id: String { rawValue }

    var icon: String {
        switch self {
        case .workshop: return "wrench.and.screwdriver.fill"
        case .orders: return "list.clipboard.fill"
        case .market: return "shippingbox.fill"
        case .locker: return "archivebox.fill"
        }
    }
}

enum GameEvent {
    case inspect
    case salvage
    case sort
    case calibrate
    case craft(DeviceKind)
    case test(DeviceKind)
    case deliver(Bool)
    case buy
    case upgrade
    case crate
}

struct TutorialStep: Identifiable {
    let id: Int
    let title: String
    let body: String
    let goal: Int
    let hint: String
}

let tutorialSteps: [TutorialStep] = [
    .init(id: 0, title: "Возьми первую вещь", body: "Нажми на предмет в завале, затем обязательно нажми «ВЗЯТЬ». Только предмет из рюкзака можно разбирать.", goal: 1, hint: "ПРЕДМЕТ → ВЗЯТЬ"),
    .init(id: 1, title: "Разбери три предмета", body: "Выбери вещь в рюкзаке и нажми «РАЗОБРАТЬ». Повтори с тремя разными предметами.", goal: 3, hint: "РЮКЗАК → ПРЕДМЕТ → РАЗОБРАТЬ ×3"),
    .init(id: 2, title: "Отсортируй пять деталей", body: "После разбора появляются партии сырья. Отсортируй пять штук — каждая даст материал.", goal: 5, hint: "СОРТИРОВАТЬ ×5"),
    .init(id: 3, title: "Запусти стенд", body: "Нажми «ВКЛЮЧИТЬ СТЕНД». Лиса оставит учебный набор материалов для первой сборки.", goal: 1, hint: "ВКЛЮЧИТЬ СТЕНД"),
    .init(id: 4, title: "Собери RELAY-7", body: "Поставь пять узлов, выставь пайку 40–65° и нажми «СОБРАТЬ УСТРОЙСТВО».", goal: 1, hint: "5 УЗЛОВ → ПАЙКА → СОБРАТЬ"),
    .init(id: 5, title: "Проверь RELAY-7", body: "Теперь нажми «СТЕНД-ТЕСТ». Тест реально регистрируется и переводит обучение дальше.", goal: 1, hint: "СТЕНД-ТЕСТ"),
    .init(id: 6, title: "Сдай первый заказ", body: "Нажми «К ЗАКАЗАМ», выбери заказ Сойки на RELAY-7 и нажми «СДАТЬ».", goal: 1, hint: "К ЗАКАЗАМ → СОЙКА → СДАТЬ"),
    .init(id: 7, title: "Рынок проснулся", body: "Купи три единицы любых материалов.", goal: 3, hint: "РЫНОК → КУПИТЬ ×3"),
    .init(id: 8, title: "Тихий курьер", body: "Собери COURIER / 2.", goal: 1, hint: "МАСТЕРСКАЯ → COURIER / 2"),
    .init(id: 9, title: "Доска заказов", body: "Закрой ещё два заказа.", goal: 2, hint: "СОБРАТЬ → ТЕСТ → СДАТЬ ×2"),
    .init(id: 10, title: "Нормальный инструмент", body: "Подними верстак до второго уровня.", goal: 1, hint: "УЛУЧШИТЬ ВЕРСТАК"),
    .init(id: 11, title: "Шкала в темноте", body: "Собери GHOST DIAL.", goal: 1, hint: "GHOST DIAL"),
    .init(id: 12, title: "Без возвратов", body: "Проведи три теста любых устройств.", goal: 3, hint: "СТЕНД-ТЕСТ ×3"),
    .init(id: 13, title: "Красная карточка", body: "Закрой один срочный заказ.", goal: 1, hint: "СРОЧНО → СДАТЬ"),
    .init(id: 14, title: "Складской лот", body: "Возьми один смешанный лот материалов.", goal: 1, hint: "РЫНОК → СКЛАДСКОЙ ЛОТ"),
    .init(id: 15, title: "Серия", body: "Собери четыре устройства подряд.", goal: 4, hint: "ЛЮБЫЕ СБОРКИ ×4"),
    .init(id: 16, title: "Имя на районе", body: "Закрой четыре заказа.", goal: 4, hint: "СДАТЬ ×4"),
    .init(id: 17, title: "Первая смена", body: "Доведи репутацию до 12.", goal: 12, hint: "ЗАКАЗЫ ПОВЫШАЮТ РЕПУТАЦИЮ")
]

struct GameSave: Codable {
    var credits: Int
    var reputation: Int
    var heat: Int
    var shiftMinute: Int
    var benchLevel: Int
    var benchOnline: Bool
    var inspected: Bool
    var unsortedScrap: Int
    var inventory: [String: Int]
    var devices: [String: Int]
    var tested: [String: Int]
    var tutorialIndex: Int
    var tutorialProgress: Int
    var nextOrderID: Int
    var orders: [Order]
    var totalBuilt: Int
    var totalDelivered: Int
    var assistMode: Bool
}

@MainActor
final class GameState: ObservableObject {
    @Published var inSession = false
    @Published var section: GameSection = .workshop
    @Published var selectedDevice: DeviceKind = .relay7
    @Published var credits = 80
    @Published var reputation = 0
    @Published var heat = 0
    @Published var shiftMinute = 0
    @Published var benchLevel = 1
    @Published var benchOnline = false
    @Published var inspected = false
    @Published var unsortedScrap = 0
    @Published var inventory: [String: Int] = [:]
    @Published var devices: [String: Int] = [:]
    @Published var tested: [String: Int] = [:]
    @Published var tutorialIndex = 0
    @Published var tutorialProgress = 0
    @Published var orders: [Order] = []
    @Published var nextOrderID = 1
    @Published var totalBuilt = 0
    @Published var totalDelivered = 0
    @Published var assistMode = true
    @Published var feed: [String] = []
    @Published var toast: String?

    private let saveKey = "underforge.save.v2"

    init() {
        if hasSave { load(openSession: false) }
    }

    var hasSave: Bool { UserDefaults.standard.data(forKey: saveKey) != nil }
    var currentTutorial: TutorialStep? { tutorialIndex < tutorialSteps.count ? tutorialSteps[tutorialIndex] : nil }
    var tutorialFinished: Bool { tutorialIndex >= tutorialSteps.count }
    var displayedGoal: Int { currentTutorial?.goal ?? 1 }
    var shiftClock: String {
        let total = 20 * 60 + shiftMinute
        return String(format: "%02d:%02d", (total / 60) % 24, total % 60)
    }

    func count(_ material: MaterialType) -> Int { inventory[material.rawValue, default: 0] }
    func deviceCount(_ kind: DeviceKind) -> Int { devices[kind.rawValue, default: 0] }
    func testedCount(_ kind: DeviceKind) -> Int { tested[kind.rawValue, default: 0] }

    func newGame() {
        credits = 80
        reputation = 0
        heat = 0
        shiftMinute = 0
        benchLevel = 1
        benchOnline = false
        inspected = false
        unsortedScrap = 0
        inventory = [:]
        devices = [:]
        tested = [:]
        tutorialIndex = 0
        tutorialProgress = 0
        nextOrderID = 1
        totalBuilt = 0
        totalDelivered = 0
        assistMode = true
        feed = ["20:00  Гараж открыт."]
        orders = []
        seedOrders()
        section = .workshop
        selectedDevice = .relay7
        inSession = true
        save()
    }

    func continueGame() { load(openSession: true) }
    func leaveToMenu() { save(); inSession = false }

    func inspectPile() {
        guard !inspected else { return }
        inspected = true
        tick(1)
        log("Первый предмет лежит в рюкзаке.")
        register(.inspect)
    }

    func salvage() {
        guard inspected else {
            show("Сначала выбери предмет и нажми ВЗЯТЬ")
            return
        }
        unsortedScrap += 2
        tick(2)
        log("Предмет разобран: детали отправлены в лоток.")
        register(.salvage)
    }

    func sortScrap() {
        guard unsortedScrap > 0 else {
            show("Сначала разбери предмет из рюкзака")
            return
        }
        unsortedScrap -= 1
        let material = MaterialType.allCases.randomElement() ?? .alloy
        add(material, amount: 1)
        tick(1)
        log("Сортировка: получен материал «\(material.rawValue)».")
        register(.sort)
    }

    func calibrateBench() {
        guard !benchOnline else { return }
        benchOnline = true
        ensureRelayTrainingKit()
        tick(2)
        log("Стенд включён. Лиса оставила комплект для RELAY-7.")
        register(.calibrate)
    }

    func canCraft(_ kind: DeviceKind) -> Bool {
        benchOnline && benchLevel >= kind.requiredBench && kind.requirements.allSatisfy { count($0.key) >= $0.value }
    }

    func craft(_ kind: DeviceKind) {
        guard benchOnline else { show("Сначала включи стенд"); return }
        guard benchLevel >= kind.requiredBench else { show("Нужен верстак уровня \(kind.requiredBench)"); return }
        guard kind.requirements.allSatisfy({ count($0.key) >= $0.value }) else {
            show("Не хватает материалов — открой Рынок или разбери ещё хлам")
            return
        }

        for (material, amount) in kind.requirements { add(material, amount: -amount) }
        devices[kind.rawValue, default: 0] += 1
        totalBuilt += 1
        selectedDevice = kind
        tick(kind.buildMinutes)
        log("\(kind.title) собран. Следующий шаг — СТЕНД-ТЕСТ.")
        register(.craft(kind))
    }

    func test(_ kind: DeviceKind) {
        guard deviceCount(kind) > testedCount(kind) else {
            show("Сначала нажми СОБРАТЬ УСТРОЙСТВО")
            return
        }
        tested[kind.rawValue, default: 0] += 1
        tick(2)
        log("\(kind.title) прошёл стенд-тест. Теперь сдай заказ.")
        register(.test(kind))
    }

    func deliver(_ order: Order) {
        guard testedCount(order.device) > 0 else {
            show("Сначала собери и протестируй \(order.device.title)")
            return
        }
        devices[order.device.rawValue, default: 0] -= 1
        tested[order.device.rawValue, default: 0] -= 1
        credits += order.reward
        reputation += order.urgent ? 2 : 1
        heat = min(100, max(0, heat + (order.urgent ? 3 : 1)))
        totalDelivered += 1
        tick(2)
        orders.removeAll { $0.id == order.id }
        log("Заказ #\(order.id) закрыт. +€\(order.reward).")
        appendOrder(forceUrgent: false)
        register(.deliver(order.urgent))
    }

    func buy(_ material: MaterialType) {
        guard credits >= material.unitPrice else { show("Не хватает денег"); return }
        credits -= material.unitPrice
        add(material, amount: 1)
        tick(1)
        register(.buy)
    }

    func buyCrate() {
        guard credits >= 45 else { show("Лот стоит €45"); return }
        credits -= 45
        for material in MaterialType.allCases { add(material, amount: Int.random(in: 1...2)) }
        tick(2)
        register(.crate)
    }

    func upgradeBench() {
        let cost = benchLevel == 1 ? 90 : 180
        guard benchLevel < 3 else { return }
        guard credits >= cost else { show("Улучшение стоит €\(cost)"); return }
        credits -= cost
        benchLevel += 1
        tick(3)
        register(.upgrade)
    }

    func addStarterMaterialsIfStuck() {
        if assistMode && tutorialIndex == 4 {
            ensureRelayTrainingKit()
            save()
        }
    }

    private func ensureRelayTrainingKit() {
        for (material, required) in DeviceKind.relay7.requirements {
            let missing = max(0, required - count(material))
            if missing > 0 { add(material, amount: missing) }
        }
    }

    private func add(_ material: MaterialType, amount: Int) {
        inventory[material.rawValue, default: 0] = max(0, inventory[material.rawValue, default: 0] + amount)
    }

    private func register(_ event: GameEvent) {
        guard let step = currentTutorial else { save(); return }
        var matched = false

        switch step.id {
        case 0:
            if case .inspect = event { matched = true }
        case 1:
            if case .salvage = event { matched = true }
        case 2:
            if case .sort = event { matched = true }
        case 3:
            if case .calibrate = event { matched = true }
        case 4:
            if case .craft(let kind) = event, kind == .relay7 { matched = true }
        case 5:
            if case .test(let kind) = event, kind == .relay7 { matched = true }
        case 6:
            if case .deliver = event { matched = true }
        case 7:
            if case .buy = event { matched = true }
        case 8:
            if case .craft(let kind) = event, kind == .courier { matched = true }
        case 9:
            if case .deliver = event { matched = true }
        case 10:
            if case .upgrade = event { matched = true }
        case 11:
            if case .craft(let kind) = event, kind == .ghostDial { matched = true }
        case 12:
            if case .test = event { matched = true }
        case 13:
            if case .deliver(let urgent) = event, urgent { matched = true }
        case 14:
            if case .crate = event { matched = true }
        case 15:
            if case .craft = event { matched = true }
        case 16:
            if case .deliver = event { matched = true }
        case 17:
            tutorialProgress = min(step.goal, reputation)
            matched = true
        default:
            break
        }

        if step.id != 17 && matched { tutorialProgress += 1 }

        if matched && tutorialProgress >= step.goal {
            tutorialIndex += 1
            tutorialProgress = 0
            if tutorialIndex == 4 { ensureRelayTrainingKit() }
            if tutorialIndex == 13 && !orders.contains(where: { $0.urgent }) { appendOrder(forceUrgent: true) }
            if tutorialIndex < tutorialSteps.count {
                show("ДАЛЬШЕ: \(tutorialSteps[tutorialIndex].hint)")
            } else {
                show("ОБУЧЕНИЕ ЗАВЕРШЕНО")
            }
        }
        save()
    }

    private func tick(_ minutes: Int) {
        shiftMinute += minutes
        if heat > 0 && shiftMinute % 10 == 0 { heat -= 1 }
    }

    private func log(_ message: String) {
        feed.insert("\(shiftClock)  \(message)", at: 0)
        if feed.count > 18 { feed.removeLast() }
    }

    private func show(_ message: String) {
        toast = message
        Task { @MainActor in
            try? await Task.sleep(for: .seconds(2.5))
            if self.toast == message { self.toast = nil }
        }
    }

    private func seedOrders() {
        orders = [
            Order(id: 1, client: "Сойка", device: .relay7, reward: 84, urgent: false, note: "Первая проверочная партия"),
            Order(id: 2, client: "Курьер 9", device: .courier, reward: 122, urgent: false, note: "Заберут у ворот"),
            Order(id: 3, client: "Радиорынок 14", device: .relay7, reward: 108, urgent: true, note: "Нужна быстрая проверка")
        ]
        nextOrderID = 4
    }

    private func appendOrder(forceUrgent: Bool) {
        let unlocked = DeviceKind.allCases.filter { $0.requiredBench <= benchLevel }
        let kind = unlocked.randomElement() ?? .relay7
        let clients = ["Сойка", "Радиорынок 14", "Северный склад", "Курьер 9", "Ломбард «Шум»", "Мастер К."]
        let urgent = forceUrgent || Int.random(in: 0...4) == 0
        orders.append(
            Order(
                id: nextOrderID,
                client: clients.randomElement() ?? "Сойка",
                device: kind,
                reward: kind.baseValue + (urgent ? kind.baseValue / 3 : Int.random(in: 0...20)),
                urgent: urgent,
                note: "Проверить на стенде"
            )
        )
        nextOrderID += 1
    }

    func save() {
        let payload = GameSave(
            credits: credits,
            reputation: reputation,
            heat: heat,
            shiftMinute: shiftMinute,
            benchLevel: benchLevel,
            benchOnline: benchOnline,
            inspected: inspected,
            unsortedScrap: unsortedScrap,
            inventory: inventory,
            devices: devices,
            tested: tested,
            tutorialIndex: tutorialIndex,
            tutorialProgress: tutorialProgress,
            nextOrderID: nextOrderID,
            orders: orders,
            totalBuilt: totalBuilt,
            totalDelivered: totalDelivered,
            assistMode: assistMode
        )
        if let data = try? JSONEncoder().encode(payload) {
            UserDefaults.standard.set(data, forKey: saveKey)
        }
    }

    private func load(openSession: Bool) {
        guard
            let data = UserDefaults.standard.data(forKey: saveKey),
            let payload = try? JSONDecoder().decode(GameSave.self, from: data)
        else { return }

        credits = payload.credits
        reputation = payload.reputation
        heat = payload.heat
        shiftMinute = payload.shiftMinute
        benchLevel = payload.benchLevel
        benchOnline = payload.benchOnline
        inspected = payload.inspected
        unsortedScrap = payload.unsortedScrap
        inventory = payload.inventory
        devices = payload.devices
        tested = payload.tested
        tutorialIndex = payload.tutorialIndex
        tutorialProgress = payload.tutorialProgress
        nextOrderID = payload.nextOrderID
        orders = payload.orders
        totalBuilt = payload.totalBuilt
        totalDelivered = payload.totalDelivered
        assistMode = payload.assistMode
        if orders.isEmpty { seedOrders() }
        inSession = openSession
    }
}
