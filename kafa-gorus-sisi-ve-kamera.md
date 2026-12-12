# Kafa geliştirmesi, görüş sisi ve kamera

Kafa geliştirmesi saldırı menzilini artırır. Oyuncu bu artışı arenada da görür. Görüş sisi geri çekilir, kamera biraz uzaklaşır ve yaklaşan düşmanlar daha erken fark edilir.

## Görüş sisi ve saldırı menzili

- Görüş yarıçapı oyuncunun **gerçek saldırı menzili** arttıkça genişler. Saldırı ve görüş aynı menzil verisinden beslenir.
- Sisin yumuşak geçişi saldırı sınırının hemen dışında başlar. Oyuncu hangi bölgeye saldırabileceğini zeminden yaklaşık olarak okuyabilir.
- Kafa takıldığı yuva fark etmeksizin görüşü genişletir. Üstteki kafa ve omuzdaki kafa aynı görüş katkısını verir. Yuvaya bağlı saldırı yönü ayrı bir davranış olarak ele alınabilir.
- Sisin içindeki düşman gövdesi gizlenebilir. Hasar verecek saldırının zemin uyarısı görünür kalır. Halka Böceği’nin çıkış halkası ve balıkçılın gaga hattı buna örnektir.

## Kamera

Kafa sayısı arttıkça kamera yumuşak biçimde uzaklaşır ve oyuncu arenanın daha büyük bir bölümünü görür. Tepeden bakış eğimi sabit kalır. İlk playtest için kamera mesafesinde yaklaşık **%12 toplam artış** üst sınır olarak denenebilir. Kesin değer, farklı ekran boyutlarında karakter ve saldırı uyarılarının okunabilirliğine göre ayarlanır.

## Parça kartı

Örnek metin **Menzil +8 · Görüş genişler**

Karttaki menzil değeri parçanın gerçek stat katkısını gösterir. Buradaki `+8` bir örnek değerdir.

## İlk playtest

Nilüferlik arenasını **0, 1 ve 3 takılı kafa** ile karşılaştırın. Aynı yaklaşma rotasını ve düşman yerleşimini kullanın.

- Kafa takıldığında sis sınırının geri çekildiği fark ediliyor mu?
- Üç kafalı oyuncu diğer havuzdan gelen tehdidi daha erken görüp rotasını değiştirebiliyor mu?
- Kamera uzaklaştığında aksolotl ve saldırı uyarıları okunabiliyor mu?
- Oyuncu, sis içinden gelen saldırının zemin uyarısını kaçabilecek kadar erken görebiliyor mu?

Bu not tasarım kararlarını ve ilk deneme değerlerini içerir. Oyun içi uygulama ve denge doğrulaması ayrı adımlardır.
