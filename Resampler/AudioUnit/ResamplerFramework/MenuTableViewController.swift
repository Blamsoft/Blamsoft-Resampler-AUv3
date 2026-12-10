//
//  MenuTableViewController.swift
//  Resampler
//
//  Created by Andrew John Best on 12/2/15.
//
//

import UIKit

protocol MenuTableViewControllerDelegate{
    func didTapMenu(_ section: String, name: String, row: Int)
}

class MenuTableViewController: UITableViewController {
    
    var delegate:MenuTableViewControllerDelegate! = nil
    var section:String! = nil

    override func viewDidLoad() {
        super.viewDidLoad()

        // Uncomment the following line to preserve selection between presentations
        // self.clearsSelectionOnViewWillAppear = false

        // Uncomment the following line to display an Edit button in the navigation bar for this view controller.
        // self.navigationItem.rightBarButtonItem = self.editButtonItem()
    }

    override func didReceiveMemoryWarning() {
        super.didReceiveMemoryWarning()
        // Dispose of any resources that can be recreated.
    }

    // MARK: - Table view data source

    override func numberOfSections(in tableView: UITableView) -> Int {
        // #warning Incomplete implementation, return the number of sections
        return 1
    }

    override func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        // #warning Incomplete implementation, return the number of rows
        return super.tableView(tableView, numberOfRowsInSection: section)
    }

    override func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        //print("cellForRowAtIndexPath");
        let cell = super.tableView(tableView, cellForRowAt: indexPath)
        cell.preservesSuperviewLayoutMargins = false
        cell.separatorInset = UIEdgeInsets.zero
        cell.layoutMargins = UIEdgeInsets.zero
        return cell
    }
    
    override func tableView(_ tableView: UITableView, didSelectRowAt indexPath: IndexPath) {
        let cell: UITableViewCell = tableView.cellForRow(at: indexPath)!
        let name: String = cell.textLabel!.text!
        tableView.deselectRow(at: indexPath, animated: true)
        delegate.didTapMenu(section, name: name, row: indexPath.row)
    }
}
