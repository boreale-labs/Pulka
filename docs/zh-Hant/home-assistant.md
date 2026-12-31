<!-- translated from docs/home-assistant.md, sha256 d57cdc5a6c70 -->
# Home Assistant 與 Boréale 代理程式

Pulka 可以告訴 [Home Assistant](https://www.home-assistant.io/) 它正在做什麼：剩餘的下載、進行中的下載、SD 卡的剩餘空間。它透過 **Boréale 代理程式**來做到，這是一個在主機背景執行的小程式，為每個 Boréale 自製軟體（目前是 PlayGuard 和 Pulka）維持一條連到你的 MQTT broker 的連線。每個自製軟體都為它加入自己的資訊和指令；代理程式則自己發布主機本身的資訊。

你需要一個 MQTT broker（Home Assistant 的 Mosquitto 附加元件即可）、Home Assistant 中的 [Boréale 整合](https://github.com/boreale-labs/boreale-ha)，以及主機上的 Atmosphère（代理程式是一個 sysmodule）。

## 在 Home Assistant 中會出現什麼

- **單靠代理程式**，不需要開啟任何自製軟體：主機的硬體、電源、網路和儲存空間、是否在線以及上次被看到的時間，還有 Boréale 自製軟體的通知。
- **搭配 Pulka**：*Pulka 剩餘下載數*、*Pulka 下載進度*、*Pulka 上次安裝*、*Pulka SD 卡剩餘空間*、*Pulka 下載中*和*Pulka 下載問題*，以及按鈕*暫停 Pulka 下載*和*繼續 Pulka 下載*。它們在 Pulka 開啟時出現，關閉時變成無法使用。這兩個按鈕可以暫停和繼續佇列。正在下載的遊戲和上次失敗的原因也會一併傳送，由整合顯示。中斷後由 Pulka 自動重試的下載在放棄之前算作剩餘，而不算失敗。
- **搭配 PlayGuard**：家長監護、遊玩時間、遊戲，以及來自 Home Assistant 的指令，如它自己的文件所述。

## 從 Pulka 設定

1. **連線 › Home Assistant › 與代理伺服器（Broker）的連線**：開啟*連線到 broker*，並填入 broker 的位址和連接埠；如果它使用*安全連線 (TLS)*，也要開啟，再填入它要求的使用者名稱和密碼。這些設定是共用的：PlayGuard 和代理程式讀取同一個檔案（`sd:/config/boreale/link.conf`），所以只需設定一次。
2. **連線 › 元件**，再次選擇 **Boréale 代理程式**：選擇**安裝**。Pulka 附帶一份代理程式，會把它放到 SD 卡上、啟動它，並檢查它是否有回應；如果新的沒有回應，會放回先前的。**隨主機啟動**會讓它在重新啟動後繼續執行。
3. 在 Home Assistant 中新增 Boréale 整合：它會自己在 broker 上找到主機。

同一個頁面之後會在有更新的代理程式發布時提供**更新**，以及**立即停止**或**立即啟動**、**回到上一個版本**和**移除**。停止或更新會讓代理程式乾淨地離開 broker，因此 Home Assistant 會看到主機離線，而不是等到逾時。

## 代理程式的版本

代理程式有自己的版本號碼，與 Pulka 的不同。上一個畫面的**立即檢查**和**每天檢查**會到 GitHub 查詢它的發布版本；沒有你的同意，不會安裝任何東西。Pulka 只提供它能與之通訊的代理程式。**版本與相容性**列出最近的版本，並說明何時要先更新 Pulka。

Pulka 開發版附帶的代理程式可能來自某個提交，而不是發布版本：這時它會顯示為 `main` 加上該提交。它不會自行更新；有更新的發布版本時，用**回到正式版本**來安裝。

## 發布 Pulka 的狀態

*連線 › Home Assistant › 發佈 Pulka 的狀態（Boréale 代理程式）*決定 Pulka 是否與代理程式交談。關閉時，它保持沉默：沒有下載、沒有剩餘空間、沒有按鈕，它的實體會變成無法使用。代理程式和其他自製軟體不受影響。

## 須知

- 代理程式和 Pulka 發布的內容，只會送到*你的* broker。
- 中介伺服器的密碼儲存在 SD 卡的 `link.conf` 中。當卡上登記的所有自製軟體和代理程式都能開啟時，Pulka 會為本主機加密它（Switch 2 上暫不加密）；在此之前仍為明文。其他作者自行讀取該檔案的自製軟體將無法再取得加密後的密碼。請使用只能存取本主機主題的使用者，並在中介伺服器支援時使用 TLS。
- 代理程式由 Pulka 或 PlayGuard 安裝，看你先使用哪一個；兩者管理的是同一個。
