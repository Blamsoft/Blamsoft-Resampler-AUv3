/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	View controller for the Resampler audio unit. This is the app extension's principal class, responsible for creating both the audio unit and its view.
*/

import UIKit
import CoreAudioKit

open class ResamplerViewController: AUViewController, AUAudioUnitFactory, UIPopoverPresentationControllerDelegate, MenuTableViewControllerDelegate {
    // MARK: Properties
    @IBOutlet weak var resamplerLogo: UIImageView!
    @IBOutlet weak var blamsoftLogo: UIImageView!
    
    @IBOutlet weak var downsamplerLabel: UILabel!
    @IBOutlet weak var quantizerLabel: UILabel!
    @IBOutlet weak var upsamplerLabel: UILabel!
    @IBOutlet weak var routingLabel: UILabel!
    
    @IBOutlet weak var downsamplerModeBox: DropdownBox!
    @IBOutlet weak var quantizerModeBox: DropdownBox!
    @IBOutlet weak var upsamplerModeBox: DropdownBox!
    @IBOutlet weak var routingModeBox: DropdownBox!

    @IBOutlet weak var downsamplerQualitySlider: LinearSlider!
    @IBOutlet weak var quantizerAlgorithmSlider: LinearSlider!
    @IBOutlet weak var upsamplerQualitySlider: LinearSlider!

    @IBOutlet weak var rateSlider: BWCircularSlider!
    @IBOutlet weak var depthSlider: BWCircularSlider!
    @IBOutlet weak var mixSlider: BWCircularSlider!
    
    @IBOutlet weak var dqDivider: UIView!
    @IBOutlet weak var quDivider: UIView!
    @IBOutlet weak var urDivider: UIView!

    @IBAction func downsamplerModeChange(_ sender: DropdownBox) {
        let builtInPlugInsURL = Bundle.main.builtInPlugInsURL!
        let pluginURL = builtInPlugInsURL.appendingPathComponent("ResamplerAppExtension.appex")
        let appExtensionBundle = Bundle(url: pluginURL)
        let storyboard = UIStoryboard(name: "DownsamplerMenu", bundle: appExtensionBundle)
        let menuViewController: MenuTableViewController = storyboard.instantiateViewController(withIdentifier: "MenuViewController") as! MenuTableViewController
        menuViewController.delegate = self
        menuViewController.section = "downsampler"
        menuViewController.modalPresentationStyle = .popover
        let tableView: UITableView = menuViewController.view as! UITableView
        let rect: CGRect = tableView.rect(forSection: tableView.numberOfSections-1)
        let width: CGFloat = 100.0
        let height: CGFloat = rect.maxY
        menuViewController.preferredContentSize = CGSize(width: width, height: height)

        let popoverMenuViewController = menuViewController.popoverPresentationController
        popoverMenuViewController?.permittedArrowDirections = .any
        popoverMenuViewController?.delegate = self
        popoverMenuViewController?.sourceView = view
        popoverMenuViewController?.sourceRect = CGRect(
            x: sender.frame.origin.x + sender.frame.size.width/2,
            y: sender.frame.origin.y + sender.frame.size.height/2,
            width: 1,
            height: 1)
       
        present(
            menuViewController,
            animated: true,
            completion: nil)
    }
    
    @IBAction func quantizerModeChange(_ sender: DropdownBox) {
        let builtInPlugInsURL = Bundle.main.builtInPlugInsURL!
        let pluginURL = builtInPlugInsURL.appendingPathComponent("ResamplerAppExtension.appex")
        let appExtensionBundle = Bundle(url: pluginURL)
        let storyboard = UIStoryboard(name: "QuantizerMenu", bundle: appExtensionBundle)
        let menuViewController: MenuTableViewController = storyboard.instantiateViewController(withIdentifier: "MenuViewController") as! MenuTableViewController
        menuViewController.delegate = self
        menuViewController.section = "quantizer"
        menuViewController.modalPresentationStyle = .popover
        let tableView: UITableView = menuViewController.view as! UITableView
        let rect: CGRect = tableView.rect(forSection: tableView.numberOfSections-1)
        let width: CGFloat = 100.0
        let height: CGFloat = rect.maxY
        menuViewController.preferredContentSize = CGSize(width: width, height: height)
        
        let popoverMenuViewController = menuViewController.popoverPresentationController
        popoverMenuViewController?.permittedArrowDirections = .any
        popoverMenuViewController?.delegate = self
        popoverMenuViewController?.sourceView = view
        popoverMenuViewController?.sourceRect = CGRect(
            x: sender.frame.origin.x + sender.frame.size.width/2,
            y: sender.frame.origin.y + sender.frame.size.height/2,
            width: 1,
            height: 1)
        
        present(
            menuViewController,
            animated: true,
            completion: nil)
    }
    
    @IBAction func upsamplerModeChange(_ sender: DropdownBox) {
        let builtInPlugInsURL = Bundle.main.builtInPlugInsURL!
        let pluginURL = builtInPlugInsURL.appendingPathComponent("ResamplerAppExtension.appex")
        let appExtensionBundle = Bundle(url: pluginURL)
        let storyboard = UIStoryboard(name: "UpsamplerMenu", bundle: appExtensionBundle)
        let menuViewController: MenuTableViewController = storyboard.instantiateViewController(withIdentifier: "MenuViewController") as! MenuTableViewController
        menuViewController.delegate = self
        menuViewController.section = "upsampler"
        menuViewController.modalPresentationStyle = .popover
        let tableView: UITableView = menuViewController.view as! UITableView
        let rect: CGRect = tableView.rect(forSection: tableView.numberOfSections-1)
        let width: CGFloat = 100.0
        let height: CGFloat = rect.maxY
        menuViewController.preferredContentSize = CGSize(width: width, height: height)
        
        let popoverMenuViewController = menuViewController.popoverPresentationController
        popoverMenuViewController?.permittedArrowDirections = .any
        popoverMenuViewController?.delegate = self
        popoverMenuViewController?.sourceView = view
        popoverMenuViewController?.sourceRect = CGRect(
            x: sender.frame.origin.x + sender.frame.size.width/2,
            y: sender.frame.origin.y + sender.frame.size.height/2,
            width: 1,
            height: 1)
        
        present(
            menuViewController,
            animated: true,
            completion: nil)
    }
    
    @IBAction func routingModeChange(_ sender: DropdownBox) {
        let builtInPlugInsURL = Bundle.main.builtInPlugInsURL!
        let pluginURL = builtInPlugInsURL.appendingPathComponent("ResamplerAppExtension.appex")
        let appExtensionBundle = Bundle(url: pluginURL)
        let storyboard = UIStoryboard(name: "RoutingMenu", bundle: appExtensionBundle)
        let menuViewController: MenuTableViewController = storyboard.instantiateViewController(withIdentifier: "MenuViewController") as! MenuTableViewController
        menuViewController.delegate = self
        menuViewController.section = "routing"
        menuViewController.modalPresentationStyle = .popover
        let tableView: UITableView = menuViewController.view as! UITableView
        let rect: CGRect = tableView.rect(forSection: tableView.numberOfSections-1)
        let width: CGFloat = 100.0
        let height: CGFloat = rect.maxY
        menuViewController.preferredContentSize = CGSize(width: width, height: height)
        
        let popoverMenuViewController = menuViewController.popoverPresentationController
        popoverMenuViewController?.permittedArrowDirections = .any
        popoverMenuViewController?.delegate = self
        popoverMenuViewController?.sourceView = view
        popoverMenuViewController?.sourceRect = CGRect(
            x: sender.frame.origin.x + sender.frame.size.width/2,
            y: sender.frame.origin.y + sender.frame.size.height/2,
            width: 1,
            height: 1)
        
        present(
            menuViewController,
            animated: true,
            completion: nil)
    }
    
    func didTapMenu(_ section: String, name: String, row: Int) {
        print("\(section) \(name), \(row)");
        dismiss(animated: true, completion: nil)
        
        if (section == "downsampler") {
            downsamplerModeParameter?.setValue(downsamplerModeParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
            downsamplerModeParameter?.setValue(Float(row), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
            downsamplerModeParameter?.setValue(Float(row), originator: nil, atHostTime: 0, eventType: .release)
            downsamplerModeBox.displayText = name
            downsamplerModeBox.setNeedsDisplay()
            if (row == 2) {
                upsamplerModeBox.displayText = name
            }
            else {
                let names: [String] = ["Classic", "Modern"]
                upsamplerModeBox.displayText = names[Int(self.upsamplerModeParameter!.value)]
            }
            upsamplerModeBox.setNeedsDisplay()
        }
        else if (section == "quantizer") {
            quantizerModeParameter?.setValue(quantizerModeParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
            quantizerModeParameter?.setValue(Float(row), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
            quantizerModeParameter?.setValue(Float(row), originator: nil, atHostTime: 0, eventType: .release)
            quantizerModeBox.displayText = name
            quantizerModeBox.setNeedsDisplay()
        }
        else if (section == "upsampler") {
            upsamplerModeParameter?.setValue(upsamplerModeParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
            upsamplerModeParameter?.setValue(Float(row), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
            upsamplerModeParameter?.setValue(Float(row), originator: nil, atHostTime: 0, eventType: .release)
            if (Int(self.downsamplerModeParameter!.value) == 2) {
                upsamplerModeBox.displayText = "Off"
            }
            else {
                upsamplerModeBox.displayText = name
            }
            upsamplerModeBox.setNeedsDisplay()
        }
        else if (section == "routing") {
            routingModeParameter?.setValue(routingModeParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
            routingModeParameter?.setValue(Float(row), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
            routingModeParameter?.setValue(Float(row), originator: nil, atHostTime: 0, eventType: .release)
            routingModeBox.displayText = name
            routingModeBox.setNeedsDisplay()
        }
    }

    // Downsampler Quality Slider
    @IBAction func downsamplerQualityChanged(_ sender: LinearSlider) {
        downsamplerQualityParameter?.setValue(Float(sender.integerValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    @IBAction func downsamplerQualityDidBegin(_ sender: LinearSlider) {
        downsamplerQualityParameter?.setValue(downsamplerQualityParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func downsamplerQualityDidEnd(_ sender: LinearSlider) {
        downsamplerQualityParameter?.setValue(Float(sender.integerValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    // Quantizer Algorithm Slider
    @IBAction func quantizerAlgorithmChanged(_ sender: LinearSlider) {
        quantizerAlgorithmParameter?.setValue(Float(sender.integerValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    @IBAction func quantizerAlgorithmDidBegin(_ sender: LinearSlider) {
        quantizerAlgorithmParameter?.setValue(quantizerAlgorithmParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func quantizerAlgorithmDidEnd(_ sender: LinearSlider) {
        quantizerAlgorithmParameter?.setValue(Float(sender.integerValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    // Upsampler Quality Slider
    @IBAction func upsamplerQualityChanged(_ sender: LinearSlider) {
        upsamplerQualityParameter?.setValue(Float(sender.integerValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    @IBAction func upsamplerQualityDidBegin(_ sender: LinearSlider) {
        upsamplerQualityParameter?.setValue(upsamplerQualityParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func upsamplerQualityDidEnd(_ sender: LinearSlider) {
        upsamplerQualityParameter?.setValue(Float(sender.integerValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%d", sender.integerValue)
    }
    
    // Rate Slider
    @IBAction func rateSliderChanged(_ sender: BWCircularSlider) {
        rateParameter?.setValue(pow(2, sender.knobValue*8.7846348455575205777914165223737)*100, originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", rateParameter!.value)
    }
    
    @IBAction func rateSliderDidBegin(_ sender: BWCircularSlider) {
        rateParameter?.setValue(rateParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func rateSliderDidEnd(_ sender: BWCircularSlider) {
        rateParameter?.setValue(pow(2, sender.knobValue*8.7846348455575205777914165223737)*100, originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", rateParameter!.value)
    }
    
    // Depth Slider
    @IBAction func depthSliderChanged(_ sender: BWCircularSlider) {
        depthParameter?.setValue(pow(2, sender.knobValue*2.6780719051126376521296805705106)*2.5, originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", depthParameter!.value)
    }
    
    @IBAction func depthSliderDidBegin(_ sender: BWCircularSlider) {
        depthParameter?.setValue(depthParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func depthSliderDidEnd(_ sender: BWCircularSlider) {
        depthParameter?.setValue(pow(2, sender.knobValue*2.6780719051126376521296805705106)*2.5, originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", depthParameter!.value)
    }
    
    // Mix Slider
    @IBAction func mixSliderChanged(_ sender: BWCircularSlider) {
        mixParameter?.setValue(100*sender.knobValue, originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    @IBAction func mixSliderDidBegin(_ sender: BWCircularSlider) {
        mixParameter?.setValue(mixParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func mixSliderDidEnd(_ sender: BWCircularSlider) {
        mixParameter?.setValue(100*sender.knobValue, originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    // Layout
    override open func viewWillLayoutSubviews() {
        let sectionWidth = view.frame.width / 3
        let downsamplerSectionCenter = sectionWidth/2
        let quantizerSectionCenter = sectionWidth + sectionWidth/2
        let upsamplerSectionCenter = 2*sectionWidth + sectionWidth/2
        
        // Dividers
        dqDivider.frame.size.width = CGFloat(max(1, Int(2*view.frame.size.width/1024)))
        dqDivider.frame.size.height = 0.75*view.frame.size.height
        dqDivider.frame.origin.x = 1*sectionWidth
        dqDivider.frame.origin.y = (view.frame.size.height - dqDivider.frame.size.height)/2
        
        quDivider.frame.size.width = CGFloat(max(1, Int(2*view.frame.size.width/1024)))
        quDivider.frame.size.height = 0.75*view.frame.size.height
        quDivider.frame.origin.x = 2*sectionWidth
        quDivider.frame.origin.y = (view.frame.size.height - quDivider.frame.size.height)/2
        
        urDivider.frame.size.width = 0.9*sectionWidth
        urDivider.frame.size.height = CGFloat(max(1, Int(2*view.frame.size.width/1024)))
        urDivider.frame.origin.x = 2*sectionWidth
        urDivider.frame.origin.y = view.frame.size.height/2 - 0.075*view.frame.size.height

        // Resampler Logo Layout
        let resamplerAspectRatio = resamplerLogo.frame.size.width/resamplerLogo.frame.size.height
        resamplerLogo.frame.size.width = 0.25*view.frame.size.width
        resamplerLogo.frame.size.height = resamplerLogo.frame.size.width/resamplerAspectRatio
        resamplerLogo.frame.origin.x = downsamplerSectionCenter - resamplerLogo.frame.size.width/2
        resamplerLogo.frame.origin.y = 0.4*resamplerLogo.frame.size.height
        
        // Blamsoft Logo Layout
        let blamsoftAspectRatio = blamsoftLogo.frame.size.width/blamsoftLogo.frame.size.height
        blamsoftLogo.frame.size.height = resamplerLogo.frame.size.height
        blamsoftLogo.frame.size.width = blamsoftAspectRatio*blamsoftLogo.frame.size.height
        blamsoftLogo.frame.origin.x = 2*sectionWidth  - blamsoftLogo.frame.size.width/5
        blamsoftLogo.frame.origin.y = view.frame.size.height - blamsoftLogo.frame.size.height - 0.4*blamsoftLogo.frame.size.height
        
        // Downsampler Label Layout
        downsamplerLabel.frame.size.width = view.frame.width/6
        downsamplerLabel.frame.size.height = 0.15*downsamplerLabel.frame.size.width
        downsamplerLabel.frame.origin.x = downsamplerSectionCenter - downsamplerLabel.frame.size.width/2 - downsamplerLabel.frame.size.width/2.3
        downsamplerLabel.frame.origin.y = 0.12*view.frame.size.height
        let downsamplerFont = UIFont(name: "Avenir", size: downsamplerLabel.frame.size.width/7)
        downsamplerLabel.font = downsamplerFont
 
        // Quantizer Label Layout
        quantizerLabel.frame.size.width = view.frame.width/6
        quantizerLabel.frame.size.height = 0.15*quantizerLabel.frame.size.width
        quantizerLabel.frame.origin.x = quantizerSectionCenter - quantizerLabel.frame.size.width/2 - quantizerLabel.frame.size.width/2.3
        quantizerLabel.frame.origin.y = 0.12*view.frame.size.height
        let quantizerFont = UIFont(name: "Avenir", size: quantizerLabel.frame.size.width/7)
        quantizerLabel.font = quantizerFont
        
        // Upsampler Label Layout
        upsamplerLabel.frame.size.width = view.frame.width/6
        upsamplerLabel.frame.size.height = 0.15*upsamplerLabel.frame.size.width
        upsamplerLabel.frame.origin.x = upsamplerSectionCenter - upsamplerLabel.frame.size.width/2 - upsamplerLabel.frame.size.width/2.3
        upsamplerLabel.frame.origin.y = 0.12*view.frame.size.height
        let upsamplerFont = UIFont(name: "Avenir", size: upsamplerLabel.frame.size.width/7)
        upsamplerLabel.font = upsamplerFont
        
        // Routing Label Layout
        routingLabel.frame.size.width = view.frame.width/6
        routingLabel.frame.size.height = 0.18*routingLabel.frame.size.width
        routingLabel.frame.origin.x = upsamplerSectionCenter - routingLabel.frame.size.width/2 - routingLabel.frame.size.width/2.3
        routingLabel.frame.origin.y = urDivider.frame.origin.y + 0.2*routingLabel.frame.size.height
        let routingFont = UIFont(name: "Avenir", size: routingLabel.frame.size.width/7)
        routingLabel.font = routingFont
        
        // Downsampler Mode Layout
        downsamplerModeBox.frame.size.width = view.frame.width/8
        downsamplerModeBox.frame.size.height = 1.0*downsamplerModeBox.frame.size.width
        downsamplerModeBox.frame.origin.x = downsamplerSectionCenter - downsamplerModeBox.frame.size.width/2 - downsamplerModeBox.frame.size.width/1.5
        downsamplerModeBox.frame.origin.y = view.frame.size.height/2 - downsamplerModeBox.frame.size.height/2 - 0.22*view.frame.size.height

        // Quantizer Mode Layout
        quantizerModeBox.frame.size.width = view.frame.width/8
        quantizerModeBox.frame.size.height = 1.0*quantizerModeBox.frame.size.width
        quantizerModeBox.frame.origin.x = quantizerSectionCenter - quantizerModeBox.frame.size.width/2 - quantizerModeBox.frame.size.width/1.5
        quantizerModeBox.frame.origin.y = view.frame.size.height/2 - quantizerModeBox.frame.size.height/2 - 0.22*view.frame.size.height

        // Upsampler Mode Layout
        upsamplerModeBox.frame.size.width = view.frame.width/8
        upsamplerModeBox.frame.size.height = 1.0*upsamplerModeBox.frame.size.width
        upsamplerModeBox.frame.origin.x = upsamplerSectionCenter - upsamplerModeBox.frame.size.width/2 - upsamplerModeBox.frame.size.width/1.5
        upsamplerModeBox.frame.origin.y = view.frame.size.height/2 - upsamplerModeBox.frame.size.height/2 - 0.22*view.frame.size.height
        
        // Downsampler Quality Layout
        downsamplerQualitySlider.frame.size.width = view.frame.width/8
        downsamplerQualitySlider.frame.size.height = 1.0*downsamplerQualitySlider.frame.size.width
        downsamplerQualitySlider.frame.origin.x = downsamplerSectionCenter - downsamplerQualitySlider.frame.size.width/2 + downsamplerQualitySlider.frame.size.width/1.5
        downsamplerQualitySlider.frame.origin.y = view.frame.size.height/2 - downsamplerQualitySlider.frame.size.height/2 - 0.22*view.frame.size.height
        
        // Quantizer Algorithm Layout
        quantizerAlgorithmSlider.frame.size.width = view.frame.width/8
        quantizerAlgorithmSlider.frame.size.height = 1.0*quantizerAlgorithmSlider.frame.size.width
        quantizerAlgorithmSlider.frame.origin.x = quantizerSectionCenter - quantizerAlgorithmSlider.frame.size.width/2 + quantizerAlgorithmSlider.frame.size.width/1.5
        quantizerAlgorithmSlider.frame.origin.y = view.frame.size.height/2 - quantizerAlgorithmSlider.frame.size.height/2 - 0.22*view.frame.size.height
        
        // Upsampler Quality Layout
        upsamplerQualitySlider.frame.size.width = view.frame.width/8
        upsamplerQualitySlider.frame.size.height = 1.0*upsamplerQualitySlider.frame.size.width
        upsamplerQualitySlider.frame.origin.x = upsamplerSectionCenter - upsamplerQualitySlider.frame.size.width/2 + upsamplerQualitySlider.frame.size.width/1.5
        upsamplerQualitySlider.frame.origin.y = view.frame.size.height/2 - upsamplerQualitySlider.frame.size.height/2 - 0.22*view.frame.size.height
        
        // Rate Knob Layout
        rateSlider.frame.size.width = view.frame.width/8
        rateSlider.frame.size.height = 1.6*rateSlider.frame.size.width
        rateSlider.frame.origin.x = downsamplerSectionCenter - rateSlider.frame.size.width/2
        rateSlider.frame.origin.y = view.frame.size.height/2 - rateSlider.frame.size.height/2 + 0.2*view.frame.size.height
        
        // Depth Knob Layout
        depthSlider.frame.size.width = view.frame.width/8
        depthSlider.frame.size.height = 1.6*depthSlider.frame.size.width
        depthSlider.frame.origin.x = quantizerSectionCenter - depthSlider.frame.size.width/2
        depthSlider.frame.origin.y = view.frame.size.height/2 - depthSlider.frame.size.height/2 + 0.2*view.frame.size.height
        
        // Mix Knob Layout
        mixSlider.frame.size.width = view.frame.width/8
        mixSlider.frame.size.height = 1.6*mixSlider.frame.size.width
        mixSlider.frame.origin.x = upsamplerSectionCenter - mixSlider.frame.size.width/2 + mixSlider.frame.size.width/2
        mixSlider.frame.origin.y = view.frame.size.height/2 - mixSlider.frame.size.height/2 + 0.21*view.frame.size.height
        
        // Routing Mode Layout
        routingModeBox.frame.size.width = view.frame.width/8
        routingModeBox.frame.size.height = 1.0*routingModeBox.frame.size.width
        routingModeBox.frame.origin.x = upsamplerSectionCenter - routingModeBox.frame.size.width/2 - routingModeBox.frame.size.width/1.5
        routingModeBox.frame.origin.y = view.frame.size.height/2 - routingModeBox.frame.size.height/2 + 0.21*view.frame.size.height
        
        guard audioUnit != nil else { return }
        connectViewWithAU()
    }
    
    /*
		When this view controller is instantiated within the ResamplerApp, its
        audio unit is created independently, and passed to the view controller here.
	*/
    open var audioUnit: AUv3Resampler? {
        didSet {
			/*
				We may be on a dispatch worker queue processing an XPC request at 
                this time, and quite possibly the main queue is busy creating the 
                view. To be thread-safe, dispatch onto the main queue.
				
				It's also possible that we are already on the main queue, so to
                protect against deadlock in that case, dispatch asynchronously.
			*/
			DispatchQueue.main.async {
				if self.isViewLoaded {
					self.connectViewWithAU()
				}
			}
        }
    }
	
    var downsamplerModeParameter: AUParameter?
    var quantizerModeParameter: AUParameter?
    var upsamplerModeParameter: AUParameter?
    var routingModeParameter: AUParameter?
    var downsamplerQualityParameter: AUParameter?
    var quantizerAlgorithmParameter: AUParameter?
    var upsamplerQualityParameter: AUParameter?
    var rateParameter: AUParameter?
    var depthParameter: AUParameter?
    var mixParameter: AUParameter?
    
	var parameterObserverToken: AUParameterObserverToken?
    
	/*
		This implements the required `NSExtensionRequestHandling` protocol method.
		Note that this may become unnecessary in the future, if `AUViewController`
        implements the override.
	*/
	open override func beginRequest(with context: NSExtensionContext) { }
	
	/*
		This implements the required `AUAudioUnitFactory` protocol method.
		When this view controller is instantiated in an extension process, it 
        creates its audio unit.
	*/
	open func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        audioUnit = try AUv3Resampler(componentDescription: componentDescription, options: [])

        return audioUnit!
	}

    /*
	public override func viewDidLoad() {
		super.viewDidLoad()
		
        guard audioUnit != nil else { return }

        connectViewWithAU()
	}
    */
    
	/*
		We can't assume anything about whether the view or the AU is created first.
		This gets called when either is being created and the other has already 
        been created.
	*/
    func parameterObserver (_ address: AUParameterAddress, value: AUValue) -> Void {
        DispatchQueue.main.async {
            if address == self.downsamplerModeParameter!.address {
                let names: [String] = ["Classic", "Modern", "Off"]
                let downsamperNameIndex = Int(value);
                if (downsamperNameIndex == 0 || downsamperNameIndex == 1 || downsamperNameIndex == 2) {
                    self.downsamplerModeBox.displayText = names[downsamperNameIndex]
                    self.downsamplerModeBox.setNeedsDisplay()
                }
                if (downsamperNameIndex == 2) {
                    self.upsamplerModeBox.displayText = "Off"
                    self.upsamplerModeBox.setNeedsDisplay()
                }
                else {
                    let upsamplerNameIndex = Int(self.upsamplerModeParameter!.value);
                    if (upsamplerNameIndex == 0 || upsamplerNameIndex == 1) {
                        self.upsamplerModeBox.displayText = names[upsamplerNameIndex]
                        self.upsamplerModeBox.setNeedsDisplay()
                    }
                }
            }
            else if address == self.quantizerModeParameter!.address {
                let names: [String] = ["Scrunch", "Scatter", "Off"]
                let quantizerNameIndex = Int(value);
                if (quantizerNameIndex == 0 || quantizerNameIndex == 1 || quantizerNameIndex == 2) {
                    self.quantizerModeBox.displayText = names[quantizerNameIndex]
                    self.quantizerModeBox.setNeedsDisplay()
                }
            }
            else if address == self.upsamplerModeParameter!.address {
                let names: [String] = ["Classic", "Modern"]
                let downsamperNameIndex = Int(self.downsamplerModeParameter!.value)
                if (downsamperNameIndex == 2) {
                    self.upsamplerModeBox.displayText = "Off"
                    self.upsamplerModeBox.setNeedsDisplay()
                }
                else {
                    let upsamplerNameIndex = Int(value);
                    if (upsamplerNameIndex == 0 || upsamplerNameIndex == 1) {
                        self.upsamplerModeBox.displayText = names[upsamplerNameIndex]
                        self.upsamplerModeBox.setNeedsDisplay()
                    }
                }
            }
            else if address == self.routingModeParameter!.address {
                let names: [String] = ["Q→D→U", "D→Q→U", "D→U→Q"]
                let routingNameIndex = Int(value);
                if (routingNameIndex == 0 || routingNameIndex == 1 || routingNameIndex == 2) {
                    self.routingModeBox.displayText = names[routingNameIndex]
                    self.routingModeBox.setNeedsDisplay()
                }
            }
            else if address == self.downsamplerQualityParameter!.address {
                let downsamplerQualityIndex = Int(value)
                if (downsamplerQualityIndex >= 0 && downsamplerQualityIndex <= 5) {
                    self.downsamplerQualitySlider.displayText = String(format: "%d", downsamplerQualityIndex)
                    self.downsamplerQualitySlider.integerValue = downsamplerQualityIndex
                    self.downsamplerQualitySlider.knobValue = value/5.0
                    self.downsamplerQualitySlider.setNeedsDisplay()
                }
            }
            else if address == self.quantizerAlgorithmParameter!.address {
                let quantizerAlgorithmIndex = Int(value)
                if (quantizerAlgorithmIndex >= 0 && quantizerAlgorithmIndex <= 5) {
                    self.quantizerAlgorithmSlider.displayText = String(format: "%d", quantizerAlgorithmIndex)
                    self.quantizerAlgorithmSlider.integerValue = quantizerAlgorithmIndex
                    self.quantizerAlgorithmSlider.knobValue = value/5.0
                    self.quantizerAlgorithmSlider.setNeedsDisplay()
                }
            }
            else if address == self.upsamplerQualityParameter!.address {
                let upsamplerQualityIndex = Int(value)
                if (upsamplerQualityIndex >= 0 && upsamplerQualityIndex <= 5) {
                    self.upsamplerQualitySlider.displayText = String(format: "%d", upsamplerQualityIndex)
                    self.upsamplerQualitySlider.integerValue = upsamplerQualityIndex
                    self.upsamplerQualitySlider.knobValue = value/5.0
                    self.upsamplerQualitySlider.setNeedsDisplay()
                }
            }
            else if address == self.rateParameter!.address {
                self.rateSlider.displayText = String(format: "%.0f", value)
                self.rateSlider.knobValue = log10(value/100)/log10(2)/8.7846348455575205777914165223737
                self.rateSlider.setNeedsDisplay()
            }
            else if address == self.depthParameter!.address {
                self.depthSlider.displayText = String(format: "%.1f", value)
                self.depthSlider.knobValue = log10(value/2.5)/log10(2)/2.6780719051126376521296805705106
                self.depthSlider.setNeedsDisplay()
            }
            else if address == self.mixParameter!.address {
                self.mixSlider.displayText = String(format: "%.0f", value)
                self.mixSlider.knobValue = value/100
                self.mixSlider.setNeedsDisplay()
            }
        }
    }
    
	func connectViewWithAU() {
		guard let paramTree = audioUnit?.parameterTree else { return }
        
        if (parameterObserverToken == nil) {
        
            downsamplerModeParameter = paramTree.value(forKey: "downsampler_mode") as? AUParameter
            quantizerModeParameter = paramTree.value(forKey: "quantizer_mode") as? AUParameter
            upsamplerModeParameter = paramTree.value(forKey: "upsampler_mode") as? AUParameter
            routingModeParameter = paramTree.value(forKey: "routing_mode") as? AUParameter
            downsamplerQualityParameter = paramTree.value(forKey: "downsampler_quality") as? AUParameter
            quantizerAlgorithmParameter = paramTree.value(forKey: "quantizer_algorithm") as? AUParameter
            upsamplerQualityParameter = paramTree.value(forKey: "upsampler_quality") as? AUParameter
            rateParameter = paramTree.value(forKey: "rate") as? AUParameter
            depthParameter = paramTree.value(forKey: "depth") as? AUParameter
            mixParameter = paramTree.value(forKey: "mix") as? AUParameter

            parameterObserverToken = paramTree.token(byAddingParameterObserver: parameterObserver)
        }
        
        parameterObserver(downsamplerModeParameter!.address, value: downsamplerModeParameter!.value)
        parameterObserver(quantizerModeParameter!.address, value: quantizerModeParameter!.value)
        parameterObserver(upsamplerModeParameter!.address, value: upsamplerModeParameter!.value)
        parameterObserver(routingModeParameter!.address, value: routingModeParameter!.value)
        parameterObserver(downsamplerQualityParameter!.address, value: downsamplerQualityParameter!.value)
        parameterObserver(quantizerAlgorithmParameter!.address, value: quantizerAlgorithmParameter!.value)
        parameterObserver(upsamplerQualityParameter!.address, value: upsamplerQualityParameter!.value)
        parameterObserver(rateParameter!.address, value: rateParameter!.value)
        parameterObserver(depthParameter!.address, value: depthParameter!.value)
        parameterObserver(mixParameter!.address, value: mixParameter!.value)

	}
}
